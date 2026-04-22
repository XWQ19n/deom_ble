/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file svc_storage.c
 * @brief ECG Storage Service Implementation - ECG 存储服务实现
 *
 * 管理 ECG 数据的文件存储，基于 drv_storage.h 设备驱动接口。
 * 本文件只使用 DRV 层接口，不直接调用 HAL Storage API。
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>

#include "03_srv/svc_storage.h"
#include "03_srv/svc_ecg_acq.h"
#include "04_drv/drv_storage.h"
#include "00_common/app_config.h"
#include "00_common/common_codec.h"

LOG_MODULE_REGISTER(svc_storage, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Constants - 常量定义
 * ============================================================================ */

#define STORAGE_BASE_PATH        "/lfs"
#define STORAGE_FILE_PREFIX      "ECG_"
#define STORAGE_FILE_EXT         ".bin"
#define STORAGE_MAX_PATH         64
#define STORAGE_MAX_FILES        32
#define STORAGE_HEADER_SIZE      16

/* ============================================================================
 * File List Cache - 文件列表缓存
 * ============================================================================ */

static char file_list_cache[STORAGE_MAX_FILES][STORAGE_MAX_PATH];
static int file_list_count;

/* ============================================================================
 * File Header - 文件头格式
 * ============================================================================ */

#define STORAGE_MAGIC           0xEC47
#define STORAGE_VERSION         0x0001

typedef struct {
    uint16_t magic;
    uint16_t version;
    uint8_t  sample_rate;
    uint8_t  time_bcd[6];       /* YY MM DD HH MM SS */
    uint32_t total_samples;
    uint16_t reserved;
} __packed storage_file_header_t;

/* ============================================================================
 * Static State - 静态状态
 * ============================================================================ */

static volatile bool recording;
static int current_fd;
static uint32_t current_samples;
static uint8_t current_sample_rate;

static struct {
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
} current_time;

typedef struct {
    svc_storage_file_cb_t callback;
    int count;
} list_context_t;

typedef struct {
    int *deleted_count;
    char *base_path;
} delete_all_context_t;

/* ============================================================================
 * Internal Helpers - 内部辅助函数
 * ============================================================================ */

static void make_file_path(char *out_path, size_t len)
{
    snprintf(out_path, len, "%s/%s%04u%02u%02u_%02u%02u%02u%s",
             STORAGE_BASE_PATH,
             STORAGE_FILE_PREFIX,
             current_time.year,
             current_time.month,
             current_time.day,
             current_time.hour,
             current_time.minute,
             current_time.second,
             STORAGE_FILE_EXT);
}

static void list_wrapper(const char *filename, void *context)
{
    list_context_t *ctx = (list_context_t *)context;

    if (file_list_count < STORAGE_MAX_FILES) {
        strncpy(file_list_cache[file_list_count], filename, STORAGE_MAX_PATH - 1);
        file_list_cache[file_list_count][STORAGE_MAX_PATH - 1] = '\0';
        file_list_count++;
    }

    if (ctx->callback) {
        ctx->callback(filename);
    }
    ctx->count++;
}

static void delete_all_wrapper(const char *filename, void *context)
{
    delete_all_context_t *ctx = (delete_all_context_t *)context;
    char full_path[STORAGE_MAX_PATH];
    snprintf(full_path, sizeof(full_path), "%s/%s", ctx->base_path, filename);
    if (drv_storage_file_delete(full_path) == 0) {
        (*ctx->deleted_count)++;
    }
}

static int write_file_header(int fd)
{
    storage_file_header_t header = {
        .magic = STORAGE_MAGIC,
        .version = STORAGE_VERSION,
        .sample_rate = current_sample_rate,
        .total_samples = 0,
        .reserved = 0,
    };

    uint8_t yy = current_time.year % 100;
    header.time_bcd[0] = common_to_bcd8(yy);
    header.time_bcd[1] = common_to_bcd8(current_time.month);
    header.time_bcd[2] = common_to_bcd8(current_time.day);
    header.time_bcd[3] = common_to_bcd8(current_time.hour);
    header.time_bcd[4] = common_to_bcd8(current_time.minute);
    header.time_bcd[5] = common_to_bcd8(current_time.second);

    int written = drv_storage_file_write(fd, (uint8_t *)&header, sizeof(header));
    return (written == sizeof(header)) ? 0 : -1;
}

/* ============================================================================
 * Public API Implementation - 公开接口实现
 * ============================================================================ */

bool svc_storage_is_recording(void)
{
    return recording;
}

int svc_storage_start_recording(void)
{
    if (recording) {
        LOG_WRN("Already recording");
        return -1;
    }

    char path[STORAGE_MAX_PATH];
    make_file_path(path, sizeof(path));

    if (drv_storage_file_exists(path)) {
        LOG_WRN("File already exists: %s", path);
    }

    current_fd = drv_storage_file_open(path,
                DRV_STORAGE_O_RDWR | DRV_STORAGE_O_CREAT | DRV_STORAGE_O_TRUNC);
    if (current_fd < 0) {
        LOG_ERR("Failed to create file: %s", path);
        return -1;
    }

    if (write_file_header(current_fd) != 0) {
        LOG_ERR("Failed to write header");
        drv_storage_file_close(current_fd);
        return -1;
    }

    recording = true;
    current_samples = 0;
    current_sample_rate = ECG_SAMPLE_RATE_250HZ;

    LOG_INF("Recording started: %s", path);
    return 0;
}

int svc_storage_stop_recording(void)
{
    if (!recording) {
        LOG_WRN("Not recording");
        return -1;
    }

    if (drv_storage_file_seek(current_fd, 11) == 0) {
        uint8_t samples_bytes[4];
        samples_bytes[0] = current_samples & 0xFF;
        samples_bytes[1] = (current_samples >> 8) & 0xFF;
        samples_bytes[2] = (current_samples >> 16) & 0xFF;
        samples_bytes[3] = (current_samples >> 24) & 0xFF;

        int written = drv_storage_file_write(current_fd, samples_bytes, 4);
        if (written != 4) {
            LOG_WRN("Failed to update sample count in header");
        }
    }

    drv_storage_file_close(current_fd);
    recording = false;

    LOG_INF("Recording stopped: %u samples", current_samples);
    return 0;
}

int svc_storage_write_packet(const void *pkt)
{
    if (!recording) {
        return -1;
    }

    int written = drv_storage_file_write(current_fd,
                        ((const ecg_pkt_t *)pkt)->data, ECG_PACKET_SIZE);
    if (written != ECG_PACKET_SIZE) {
        LOG_ERR("Write failed: %d", written);
        return -1;
    }

    current_samples += ECG_SAMPLES_PER_PACKET;
    return 0;
}

int svc_storage_list_recordings(svc_storage_file_cb_t callback)
{
    list_context_t ctx = {
        .callback = callback,
        .count = 0
    };

    int ret = drv_storage_list(STORAGE_BASE_PATH, list_wrapper, &ctx);
    return (ret == 0) ? ctx.count : -1;
}

int svc_storage_refresh_file_list(void)
{
    file_list_count = 0;
    return svc_storage_list_recordings(NULL);
}

int svc_storage_get_file_by_index(int index, char *out_filename, size_t len)
{
    if (index < 0 || index >= file_list_count) {
        return -1;
    }

    strncpy(out_filename, file_list_cache[index], len - 1);
    out_filename[len - 1] = '\0';
    return 0;
}

int svc_storage_get_file_info(const char *filename, uint32_t *out_size)
{
    char full_path[STORAGE_MAX_PATH];
    snprintf(full_path, sizeof(full_path), "%s/%s", STORAGE_BASE_PATH, filename);

    int size = drv_storage_file_size(full_path);
    if (size < 0) {
        return -1;
    }

    if (out_size) {
        *out_size = (uint32_t)size;
    }

    return 0;
}

int svc_storage_delete_recording(const char *filename)
{
    char full_path[STORAGE_MAX_PATH];
    snprintf(full_path, sizeof(full_path), "%s/%s", STORAGE_BASE_PATH, filename);

    return drv_storage_file_delete(full_path);
}

int svc_storage_delete_all_recordings(void)
{
    int deleted = 0;
    delete_all_context_t ctx = {
        .deleted_count = &deleted,
        .base_path = (char *)STORAGE_BASE_PATH
    };

    drv_storage_list(STORAGE_BASE_PATH, delete_all_wrapper, &ctx);
    return deleted;
}

uint32_t svc_storage_get_free_space(void)
{
    return drv_storage_get_free_space();
}

uint32_t svc_storage_get_total_space(void)
{
    return drv_storage_get_total_space();
}

int svc_storage_get_recording_count(void)
{
    return svc_storage_list_recordings(NULL);
}

void svc_storage_set_time(uint16_t year, uint8_t month, uint8_t day,
                          uint8_t hour, uint8_t minute, uint8_t second)
{
    current_time.year = year;
    current_time.month = month;
    current_time.day = day;
    current_time.hour = hour;
    current_time.minute = minute;
    current_time.second = second;

    LOG_INF("Time set: %04u-%02u-%02u %02u:%02u:%02u",
            year, month, day, hour, minute, second);
}

/* ============================================================================
 * Storage Self-Test - 存储自检
 * ============================================================================ */

static int storage_self_test(void)
{
    const char *test_path = "/lfs/_test.bin";
    const uint8_t test_data[] = { 0xEC, 0x47, 0x01, 0x02, 0x03, 0x04 };
    uint8_t read_buf[sizeof(test_data)];

    int fd = drv_storage_file_open(test_path,
                DRV_STORAGE_O_WRITE | DRV_STORAGE_O_CREAT | DRV_STORAGE_O_TRUNC);
    if (fd < 0) {
        LOG_ERR("Self-test: open for write failed");
        return -1;
    }

    int written = drv_storage_file_write(fd, test_data, sizeof(test_data));
    drv_storage_file_close(fd);

    if (written != (int)sizeof(test_data)) {
        LOG_ERR("Self-test: write failed (%d/%u)", written, sizeof(test_data));
        return -1;
    }
    LOG_INF("Self-test: write OK (%d bytes)", written);

    fd = drv_storage_file_open(test_path, DRV_STORAGE_O_READ);
    if (fd < 0) {
        LOG_ERR("Self-test: open for read failed");
        return -1;
    }

    int nread = drv_storage_file_read(fd, read_buf, sizeof(read_buf));
    drv_storage_file_close(fd);

    if (nread != (int)sizeof(test_data)) {
        LOG_ERR("Self-test: read length mismatch (%d/%u)", nread, sizeof(test_data));
        return -1;
    }

    if (memcmp(test_data, read_buf, sizeof(test_data)) != 0) {
        LOG_ERR("Self-test: data mismatch!");
        LOG_HEXDUMP_ERR(read_buf, sizeof(read_buf), "read");
        return -1;
    }
    LOG_INF("Self-test: read+verify OK");

    drv_storage_file_delete(test_path);
    LOG_INF("Self-test: PASSED");

    return 0;
}

int svc_storage_init(void)
{
    int ret = drv_storage_init();
    if (ret != 0) {
        LOG_ERR("Storage init failed");
        return -1;
    }

    svc_storage_set_time(2026, 1, 1, 0, 0, 0);

    recording = false;

    if (storage_self_test() != 0) {
        LOG_ERR("Storage self-test FAILED");
        return -1;
    }

    LOG_INF("Storage service initialized");
    return 0;
}

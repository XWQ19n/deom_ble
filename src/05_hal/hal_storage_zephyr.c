/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_storage_zephyr.c
 * @brief Storage Driver Implementation for Zephyr
 *
 * 基于 Zephyr File System API 实现 hal_storage.h 接口。
 * 使用 LittleFS 文件系统挂载到外部 SPI NOR Flash (W25Q32)。
 *
 * 文件系统挂载点: /lfs
 * Flash 分区: storage_partition_external (PM: external_flash)
 *
 * 未来切换 MKDV1GCL SD NAND 时:
 *   1. 修改 overlay: SPI NOR → SD 卡节点
 *   2. 修改 prj.conf: LittleFS → FatFs
 *   3. 本文件改为 FatFs 挂载
 *   服务层和 HAL 层无需改动。
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/fs/fs.h>
#include <zephyr/fs/littlefs.h>
#include <zephyr/storage/flash_map.h>

#include "05_hal/hal_storage.h"

LOG_MODULE_REGISTER(hal_storage, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Constants - 常量定义
 * ============================================================================ */

#define STORAGE_MOUNT_POINT        "/lfs"

/*
 * NCS v3.2.4 分区管理器将外部 W25Q32 命名为 "external_flash"
 * 对应 pm_config.h 中的 PM_EXTERNAL_FLASH_ID (=1)
 */
#define STORAGE_PARTITION_ID       FIXED_PARTITION_ID(external_flash)
#define STORAGE_MAX_PATH_LEN       64
#define STORAGE_MAX_FILES          64

/*
 * W25Q32 擦除块大小 = 4096B (0x1000)
 * fs_statvfs().f_bsize 在 LittleFS 中返回 read_size (默认 16B)，不是实际块大小。
 * 必须用 f_blocks × 实际块大小 才能得到正确的存储容量。
 */
#define SPI_NOR_ERASE_BLOCK_SIZE   4096

/* ============================================================================
 * Static State - 静态状态
 * ============================================================================ */

static bool fs_mounted;
static struct fs_mount_t storage_mount;

/* ============================================================================
 * LittleFS Configuration
 * ============================================================================ */

static struct fs_file_t lfs_file_desc[8];
static struct fs_dir_t lfs_dir_desc[4];
static struct fs_littlefs lfs_cfg;

/* ============================================================================
 * Public API Implementation - 公开接口实现
 * ============================================================================ */

hal_status_t hal_storage_init(void)
{
    storage_mount = (struct fs_mount_t) {
        .type = FS_LITTLEFS,
        .fs_data = &lfs_cfg,
        .storage_dev = (void *)STORAGE_PARTITION_ID,
        .mnt_point = STORAGE_MOUNT_POINT,
    };

    int err = fs_mount(&storage_mount);
    if (err) {
        LOG_ERR("Failed to mount LittleFS: %d", err);
        return HAL_ERROR;
    }

    fs_mounted = true;

    uint32_t total = hal_storage_get_total_space();
    uint32_t free_space = hal_storage_get_free_space();

    LOG_INF("LittleFS mounted: %u KB total, %u KB free",
            total / 1024, free_space / 1024);

    return HAL_OK;
}

hal_status_t hal_storage_deinit(void)
{
    if (!fs_mounted) {
        return HAL_ERROR;
    }

    int err = fs_unmount(&storage_mount);
    if (err) {
        LOG_ERR("Failed to unmount: %d", err);
        return HAL_ERROR;
    }

    fs_mounted = false;
    LOG_INF("LittleFS unmounted");
    return HAL_OK;
}

int hal_storage_file_open(const char *path, int flags)
{
    if (!fs_mounted) {
        return -1;
    }

    struct fs_file_t *filep = &lfs_file_desc[0];
    int fs_flags = 0;

    if (flags & HAL_STORAGE_O_READ)   fs_flags |= FS_O_READ;
    if (flags & HAL_STORAGE_O_WRITE)  fs_flags |= FS_O_WRITE;
    if (flags & HAL_STORAGE_O_CREAT)  fs_flags |= FS_O_CREATE;
    if (flags & HAL_STORAGE_O_APPEND) fs_flags |= FS_O_APPEND;
    if (flags & HAL_STORAGE_O_TRUNC)  fs_flags |= FS_O_TRUNC;

    int err = fs_open(filep, path, fs_flags);
    if (err) {
        LOG_ERR("Failed to open %s: %d", path, err);
        return -1;
    }

    return 0;
}

hal_status_t hal_storage_file_close(int fd)
{
    ARG_UNUSED(fd);

    struct fs_file_t *filep = &lfs_file_desc[0];

    int err = fs_close(filep);
    if (err) {
        LOG_ERR("Failed to close file: %d", err);
        return HAL_ERROR;
    }

    return HAL_OK;
}

int hal_storage_file_write(int fd, const uint8_t *data, uint16_t len)
{
    ARG_UNUSED(fd);

    struct fs_file_t *filep = &lfs_file_desc[0];

    ssize_t written = fs_write(filep, data, len);
    if (written < 0) {
        LOG_ERR("Write failed: %zd", written);
        return (int)written;
    }

    return (int)written;
}

int hal_storage_file_read(int fd, uint8_t *buf, uint16_t len)
{
    ARG_UNUSED(fd);

    struct fs_file_t *filep = &lfs_file_desc[0];

    ssize_t bytes_read = fs_read(filep, buf, len);
    if (bytes_read < 0) {
        LOG_ERR("Read failed: %zd", bytes_read);
        return (int)bytes_read;
    }

    return (int)bytes_read;
}

hal_status_t hal_storage_file_seek(int fd, uint32_t offset)
{
    ARG_UNUSED(fd);

    struct fs_file_t *filep = &lfs_file_desc[0];

    int err = fs_seek(filep, offset, FS_SEEK_SET);
    if (err) {
        LOG_ERR("Seek failed: %d", err);
        return HAL_ERROR;
    }

    return HAL_OK;
}

hal_status_t hal_storage_file_delete(const char *path)
{
    if (!fs_mounted) {
        return HAL_ERROR;
    }

    int err = fs_unlink(path);
    if (err) {
        LOG_ERR("Failed to delete %s: %d", path, err);
        return HAL_ERROR;
    }

    return HAL_OK;
}

bool hal_storage_file_exists(const char *path)
{
    struct fs_dirent entry;

    int err = fs_stat(path, &entry);
    return (err == 0);
}

int hal_storage_file_size(const char *path)
{
    struct fs_dirent entry;

    int err = fs_stat(path, &entry);
    if (err) {
        return -1;
    }

    return entry.size;
}

hal_status_t hal_storage_list(const char *path, hal_storage_list_cb_t callback, void *context)
{
    if (!fs_mounted || !callback) {
        return HAL_ERROR;
    }

    struct fs_dir_t *dirp = &lfs_dir_desc[0];
    struct fs_dirent entry;

    int err = fs_opendir(dirp, path);
    if (err) {
        LOG_ERR("Failed to open directory %s: %d", path, err);
        return HAL_ERROR;
    }

    while (true) {
        err = fs_readdir(dirp, &entry);
        if (err || entry.name[0] == '\0') {
            break;
        }

        if (strcmp(entry.name, ".") == 0 || strcmp(entry.name, "..") == 0) {
            continue;
        }

        callback(entry.name, context);
    }

    fs_closedir(dirp);
    return HAL_OK;
}

uint32_t hal_storage_get_free_space(void)
{
    if (!fs_mounted) {
        return 0;
    }

    struct fs_statvfs stat;
    int err = fs_statvfs(STORAGE_MOUNT_POINT, &stat);
    if (err) {
        LOG_ERR("Failed to get statvfs: %d", err);
        return 0;
    }

    return stat.f_bfree * SPI_NOR_ERASE_BLOCK_SIZE;
}

uint32_t hal_storage_get_total_space(void)
{
    if (!fs_mounted) {
        return 0;
    }

    struct fs_statvfs stat;
    int err = fs_statvfs(STORAGE_MOUNT_POINT, &stat);
    if (err) {
        LOG_ERR("Failed to get statvfs: %d", err);
        return 0;
    }

    return stat.f_blocks * SPI_NOR_ERASE_BLOCK_SIZE;
}

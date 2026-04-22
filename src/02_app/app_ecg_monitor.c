/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file app_ecg_monitor.c
 * @brief ECG Monitor Application - ECG 监护应用状态机实现
 *
 * 纯业务逻辑：
 * - 管理 IDLE → CONNECTED → SAMPLING/RECORDING 状态转换
 * - 响应 BLE 回调事件
 * - 控制采集服务和发送服务的启停
 *
 * 本文件只调用 Service 层 API，不包含任何硬件操作或平台特定代码。
 */

#include <zephyr/logging/log.h>

#include "02_app/app_ecg_monitor.h"
#include "03_srv/svc_ecg_acq.h"
#include "03_srv/svc_ecg_ble.h"
#include "03_srv/svc_storage.h"
#include "00_common/app_config.h"
#include "00_common/common_codec.h"

LOG_MODULE_REGISTER(app_ecg_monitor, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Application State - 应用状态
 * ============================================================================ */

static enum app_state current_state = APP_STATE_IDLE;
static uint8_t current_sample_rate = ECG_SAMPLE_RATE_250HZ;

/* ============================================================================
 * Deferred Work - 延迟执行（避免阻塞 BT RX WQ）
 *
 * on_ctrl_command 在 BT RX WQ 上下文执行，其中 svc_ecg_acq_stop
 * 和 svc_ecg_ble_stop 会阻塞等待线程确认（200-300ms）。
 * 必须通过 k_work 延迟到 system workqueue，否则 BT RX WQ 被阻塞
 * 导致 BLE supervision timeout (0x08 断连)。
 * ============================================================================ */

static struct k_work stop_sampling_work;
static struct k_work stop_recording_work;
static struct k_work start_recording_work;

static void stop_sampling_work_handler(struct k_work *work)
{
    svc_ecg_acq_stop();
    svc_ecg_ble_stop();
    svc_ecg_acq_set_simulation(false);
    current_state = APP_STATE_CONNECTED;
    svc_ecg_ble_set_device_status(0x00);
    LOG_INF("App: ECG sampling STOPPED (deferred)");
}

static void stop_recording_work_handler(struct k_work *work)
{
    svc_storage_stop_recording();
    svc_ecg_acq_stop();
    current_state = APP_STATE_CONNECTED;
    svc_ecg_ble_set_device_status(0x00);
    LOG_INF("App: ECG recording STOPPED (deferred)");
}

static void start_recording_work_handler(struct k_work *work)
{
    int err = svc_storage_start_recording();
    if (err == 0) {
        current_state = APP_STATE_RECORDING;
        svc_ecg_ble_set_device_status(0x02);
        svc_ecg_acq_start();
        LOG_INF("App: ECG recording STARTED (deferred)");
    } else {
        current_state = APP_STATE_CONNECTED;
        LOG_ERR("App: Failed to start recording (deferred)");
    }
}

/* ============================================================================
 * Command Response Format - 命令响应格式
 * ============================================================================ */

/* LIST_FILES 响应包格式:
 * Byte 0:   响应类型 (0x10 = 文件列表项)
 * Byte 1:   文件索引
 * Byte 2-3: 文件大小 (小端序, KB)
 * Byte 4-23: 文件名 (ECG_YYYYMMDD_HHMMSS.bin)
 */

/* STORAGE_STATUS 响应包格式:
 * Byte 0:   响应类型 (0x15 = 存储状态)
 * Byte 1-4: 剩余空间 (小端序, KB)
 * Byte 5-8: 总容量 (小端序, KB)
 * Byte 9-10: 文件数量 (小端序)
 */

/* DELETE_FILE 响应包格式:
 * Byte 0:   响应类型 (0x14 = 删除结果)
 * Byte 1:   结果 (0x00=成功, 0x01=失败)
 */

/* ============================================================================
 * BLE Event Callbacks - BLE 事件回调
 * ============================================================================ */

static void on_ble_connected(void)
{
    current_state = APP_STATE_CONNECTED;
    svc_ecg_ble_set_device_status(0x00);
    LOG_INF("App: Connected");
}

static void on_ble_disconnected(uint8_t reason)
{
    LOG_INF("App: Disconnected (reason 0x%02x)", reason);

    /* 注意：此处仍在 BT RX WQ 上下文，但断连后 BLE 通信已停止，
     * 后续无 LL 事件需要处理，短时阻塞可接受。
     * 对于更严格的场景，也可改为 k_work_submit。 */
    if (current_state == APP_STATE_SAMPLING) {
        svc_ecg_acq_stop();
        svc_ecg_ble_stop();
        svc_ecg_acq_set_simulation(false);
    }

    if (current_state == APP_STATE_RECORDING) {
        svc_storage_stop_recording();
        svc_ecg_acq_stop();
    }

    current_state = APP_STATE_IDLE;
}

static void on_mtu_updated(uint16_t mtu)
{
    LOG_INF("App: MTU updated to %u", mtu);
}

static void on_ctrl_command(uint8_t cmd, const uint8_t *data, uint16_t len)
{
    switch (cmd) {
    /* ------------------------------------------------------------------
     * 实时采样模式 (BLE 流式传输)
     * ------------------------------------------------------------------ */
    case ECG_CMD_START:
        if (current_state == APP_STATE_CONNECTED && svc_ecg_ble_is_connected()) {
            current_state = APP_STATE_SAMPLING;
            svc_ecg_ble_set_device_status(0x01);
            svc_ecg_acq_start();
            svc_ecg_ble_start();
            LOG_INF("App: ECG sampling STARTED");
        } else {
            LOG_WRN("App: Cannot start sampling (state=%d, connected=%d)",
                    current_state, svc_ecg_ble_is_connected());
        }
        break;

    case ECG_CMD_STOP:
        if (current_state == APP_STATE_SAMPLING) {
            /* 延迟执行：stop 操作含阻塞等待，不能在 BT RX WQ 中直接调用 */
            k_work_submit(&stop_sampling_work);
        }
        break;

    /* ------------------------------------------------------------------
     * 录制模式 (Flash 存储，不发送 BLE)
     * ------------------------------------------------------------------ */
    case ECG_CMD_RECORD_START:
        if (current_state == APP_STATE_CONNECTED) {
            /* 延迟执行：Flash 操作可能阻塞 */
            k_work_submit(&start_recording_work);
        } else {
            LOG_WRN("App: Cannot start recording (state=%d)", current_state);
        }
        break;

    case ECG_CMD_RECORD_STOP:
        if (current_state == APP_STATE_RECORDING) {
            /* 延迟执行：stop 操作含阻塞等待 */
            k_work_submit(&stop_recording_work);
        }
        break;

    /* ------------------------------------------------------------------
     * 时间同步
     * ------------------------------------------------------------------ */
    case ECG_CMD_SET_TIME:
        if (data && len >= 6) {
            /* BCD 解码: YYMMDDHHMMSS */
            uint16_t year = 2000 + common_from_bcd8(data[0]);
            uint8_t  month = common_from_bcd8(data[1]);
            uint8_t  day   = common_from_bcd8(data[2]);
            uint8_t  hour  = common_from_bcd8(data[3]);
            uint8_t  minute = common_from_bcd8(data[4]);
            uint8_t  second = common_from_bcd8(data[5]);

            svc_storage_set_time(year, month, day, hour, minute, second);
            LOG_INF("App: Time set to %04u-%02u-%02u %02u:%02u:%02u",
                    year, month, day, hour, minute, second);
        }
        break;

    /* ------------------------------------------------------------------
     * 文件管理命令
     * ------------------------------------------------------------------ */
    case ECG_CMD_LIST_FILES:
        {
            /* 采样中不允许查询文件列表，避免响应与 ECG 数据在同一个
             * Notify 特征值上交叉发送导致手机端解析混乱 */
            if (current_state == APP_STATE_SAMPLING) {
                LOG_WRN("App: Cannot list files while sampling");
                break;
            }
            /* 刷新文件列表缓存 */
            int count = svc_storage_refresh_file_list();
            LOG_INF("App: List files - %d files", count);

            if (count > 0) {
                /* 发送每个文件的响应 */
                for (int i = 0; i < count && i < 128; i++) {
                    uint8_t resp[24];
                    char filename[32];

                    if (svc_storage_get_file_by_index(i, filename, sizeof(filename)) == 0) {
                        uint32_t size = 0;
                        svc_storage_get_file_info(filename, &size);

                        resp[0] = ECG_CMD_LIST_FILES;  /* 响应类型 */
                        resp[1] = (uint8_t)i;          /* 文件索引 */
                        resp[2] = size & 0xFF;         /* 大小 KB (低字节) */
                        resp[3] = (size >> 8) & 0xFF;  /* 大小 KB (高字节) */

                        /* 文件名 (20 字节) */
                        memset(&resp[4], 0, 20);
                        strncpy((char *)&resp[4], filename, 19);

                        svc_ecg_ble_send_response(resp, sizeof(resp));
                        k_yield();  /* 让 BLE 发送处理 */
                    }
                }
            }

            /* 发送结束标记 (索引 = 0xFF) */
            uint8_t end_resp[24] = {ECG_CMD_LIST_FILES, 0xFF};
            svc_ecg_ble_send_response(end_resp, 2);
        }
        break;

    case ECG_CMD_DELETE_FILE:
        if (data && len >= 1) {
            uint8_t file_idx = data[0];
            LOG_INF("App: Delete file index %d", file_idx);

            uint8_t resp[2] = {ECG_CMD_DELETE_FILE, 0x01};  /* 默认失败 */

            /* 刷新列表获取文件名 */
            int count = svc_storage_refresh_file_list();
            if (count > 0 && file_idx < count) {
                char filename[32];
                if (svc_storage_get_file_by_index(file_idx, filename, sizeof(filename)) == 0) {
                    int ret = svc_storage_delete_recording(filename);
                    if (ret == 0) {
                        resp[1] = 0x00;  /* 成功 */
                    }
                }
            }

            svc_ecg_ble_send_response(resp, sizeof(resp));
        }
        break;

    case ECG_CMD_STORAGE_STATUS:
        {
            uint32_t free_space = svc_storage_get_free_space();
            uint32_t total_space = svc_storage_get_total_space();
            int file_count = svc_storage_get_recording_count();

            LOG_INF("App: Storage - %u KB free / %u KB total, %d files",
                    free_space / 1024, total_space / 1024, file_count);

            /* 发送存储状态响应 */
            uint8_t resp[11];
            resp[0] = ECG_CMD_STORAGE_STATUS;
            resp[1] = (free_space >> 0) & 0xFF;
            resp[2] = (free_space >> 8) & 0xFF;
            resp[3] = (free_space >> 16) & 0xFF;
            resp[4] = (free_space >> 24) & 0xFF;
            resp[5] = (total_space >> 0) & 0xFF;
            resp[6] = (total_space >> 8) & 0xFF;
            resp[7] = (total_space >> 16) & 0xFF;
            resp[8] = (total_space >> 24) & 0xFF;
            resp[9] = file_count & 0xFF;
            resp[10] = (file_count >> 8) & 0xFF;

            svc_ecg_ble_send_response(resp, sizeof(resp));
        }
        break;

    /* ------------------------------------------------------------------
     * 通用命令
     * ------------------------------------------------------------------ */
    case ECG_CMD_SET_SAMPLE_RATE:
        if (data && len >= 1) {
            if (data[0] != ECG_SAMPLE_RATE_250HZ &&
                data[0] != ECG_SAMPLE_RATE_500HZ) {
                LOG_WRN("App: Invalid sample rate 0x%02x", data[0]);
                break;
            }
            current_sample_rate = data[0];
            svc_ecg_acq_set_sample_rate(current_sample_rate);
            LOG_INF("App: Sample rate set to %s",
                    current_sample_rate == ECG_SAMPLE_RATE_250HZ ? "250Hz" : "500Hz");
        }
        break;

    case ECG_CMD_GET_STATUS:
        LOG_INF("App: Status query - state=%d, rate=%d",
                current_state, current_sample_rate);
        break;

    case ECG_CMD_RESET_LH00191:
        LOG_INF("App: LH001-91 reset command");
        /* 采集驱动 reset 在 drv_lh00191.c 中处理 */
        break;

    case ECG_CMD_START_SIM:
        if (current_state == APP_STATE_CONNECTED && svc_ecg_ble_is_connected()) {
            svc_ecg_acq_set_simulation(true);
            current_state = APP_STATE_SAMPLING;
            svc_ecg_ble_set_device_status(0x01);
            svc_ecg_acq_start();
            svc_ecg_ble_start();
            LOG_INF("App: ECG SIMULATION STARTED (sine wave)");
        } else {
            LOG_WRN("App: Cannot start simulation (state=%d, connected=%d)",
                    current_state, svc_ecg_ble_is_connected());
        }
        break;

    default:
        LOG_WRN("App: Unknown command 0x%02x", cmd);
        break;
    }
}

static void on_data_notify_enabled(bool enabled)
{
    LOG_INF("App: ECG data notify %s", enabled ? "enabled" : "disabled");
}

static void on_lead_notify_enabled(bool enabled)
{
    LOG_INF("App: Lead status notify %s", enabled ? "enabled" : "disabled");
}

/* ============================================================================
 * Public API - 公开接口
 * ============================================================================ */

int app_ecg_monitor_init(void)
{
    /* 注册 BLE 事件回调（通过服务层） */
    static const svc_ble_cbs_t ble_cbs = {
        .on_connected            = on_ble_connected,
        .on_disconnected         = on_ble_disconnected,
        .on_mtu_updated          = on_mtu_updated,
        .on_ctrl_command         = on_ctrl_command,
        .on_data_notify_enabled  = on_data_notify_enabled,
        .on_lead_notify_enabled  = on_lead_notify_enabled,
    };

    int err = svc_ecg_ble_init(&ble_cbs);
    if (err) {
        LOG_ERR("BLE init failed");
        return err;
    }

    /* 初始化延迟执行 work（避免在 BT RX WQ 中阻塞） */
    k_work_init(&stop_sampling_work, stop_sampling_work_handler);
    k_work_init(&stop_recording_work, stop_recording_work_handler);
    k_work_init(&start_recording_work, start_recording_work_handler);

    current_state = APP_STATE_IDLE;

    LOG_INF("ECG monitor initialized");
    return 0;
}

uint8_t app_ecg_monitor_get_state(void)
{
    return (uint8_t)current_state;
}

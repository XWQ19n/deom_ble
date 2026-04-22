/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file svc_ecg_ble.c
 * @brief ECG BLE 发送服务实现
 *
 * 从采集服务的 FIFO 取包，并通过 DRV BLE 接口发给手机。
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "03_srv/svc_ecg_ble.h"
#include "03_srv/svc_ecg_acq.h"
#include "04_drv/drv_ble.h"
#include "00_common/common.h"

LOG_MODULE_REGISTER(svc_ecg_ble, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Thread config
 * ========================================================================== */

#define BLE_TX_THREAD_PRIORITY   -2
#define BLE_TX_THREAD_STACKSIZE  2048

static K_THREAD_STACK_DEFINE(tx_thread_stack, BLE_TX_THREAD_STACKSIZE);
static struct k_thread tx_thread_data;
static k_tid_t tx_tid;

/* ============================================================================
 * State
 * ========================================================================== */

static volatile bool tx_running;
static struct k_sem tx_stop_ack_sem;

/* ============================================================================
 * BLE TX thread
 * ========================================================================== */

static void ble_tx_thread(void *p1, void *p2, void *p3)
{
    LOG_INF("BLE TX thread started");

    struct k_fifo *acq_fifo = svc_ecg_acq_get_fifo();

    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    while (1) {
        /* 最多等 100 ms，便于 stop 时及时退出。 */
        ecg_pkt_t *pkt = k_fifo_get(acq_fifo, K_MSEC(100));

        if (!pkt) {
            if (!tx_running) {
                /* 线程进入挂起前给 stop 方一个确认。 */
                k_sem_give(&tx_stop_ack_sem);
                k_thread_suspend(k_current_get());
            }
            continue;
        }

        svc_ecg_link_stats_note_fifo_take();

        if (!tx_running) {
            svc_ecg_link_stats_note_fifo_drop();
            svc_ecg_acq_free_pkt(pkt);
            continue;
        }

        if (!drv_ble_is_connected() || !drv_ble_ecg_notify_enabled()) {
            svc_ecg_link_stats_note_fifo_drop();
            svc_ecg_acq_free_pkt(pkt);
            continue;
        }

        int ret = drv_ble_send_ecg(pkt->data, pkt->data_len);
        if (ret != 0) {
            svc_ecg_link_stats_note_notify_result(false);
            LOG_WRN("BLE send failed: %d", ret);
        } else {
            svc_ecg_link_stats_note_notify_result(true);
        }

        svc_ecg_acq_free_pkt(pkt);
    }
}

/* ============================================================================
 * Public API
 * ========================================================================== */

int svc_ecg_ble_init(const svc_ble_cbs_t *cbs)
{
    if (!cbs) {
        return -1;
    }

    /*
     * svc_ble_cbs_t 和 drv_ble_cbs_t 布局一致。
     * 这里必须用 static，避免函数返回后回调指针失效。
     */
    static drv_ble_cbs_t ble_cbs;

    ble_cbs.on_connected           = cbs->on_connected;
    ble_cbs.on_disconnected        = cbs->on_disconnected;
    ble_cbs.on_mtu_updated         = cbs->on_mtu_updated;
    ble_cbs.on_ctrl_command        = cbs->on_ctrl_command;
    ble_cbs.on_data_notify_enabled = cbs->on_data_notify_enabled;
    ble_cbs.on_lead_notify_enabled = cbs->on_lead_notify_enabled;

    int ret = drv_ble_init(&ble_cbs);
    if (ret != 0) {
        LOG_ERR("BLE stack init failed");
        return -1;
    }

    tx_running = false;
    k_sem_init(&tx_stop_ack_sem, 0, 1);

    /* 线程先创建后挂起，真正开始发送时再 resume。 */
    tx_tid = k_thread_create(&tx_thread_data, tx_thread_stack,
                             K_THREAD_STACK_SIZEOF(tx_thread_stack),
                             ble_tx_thread, NULL, NULL, NULL,
                             BLE_TX_THREAD_PRIORITY, 0, K_NO_WAIT);

    k_thread_name_set(tx_tid, "ble_tx");
    k_thread_suspend(tx_tid);

    LOG_INF("BLE TX service initialized");
    return 0;
}

int svc_ecg_ble_start(void)
{
    LOG_INF("Starting BLE TX service");

    tx_running = true;
    k_thread_resume(tx_tid);

    return 0;
}

int svc_ecg_ble_stop(void)
{
    LOG_INF("Stopping BLE TX service");

    /* 线程会在下一次超时或处理完当前包后自行挂起。 */
    tx_running = false;

    /* 100 ms FIFO timeout + 少量处理时间，300 ms 足够收尾。 */
    k_sem_reset(&tx_stop_ack_sem);
    k_sem_take(&tx_stop_ack_sem, K_MSEC(300));

    /* 停止后把残留包释放掉，避免占住包池。 */
    struct k_fifo *acq_fifo = svc_ecg_acq_get_fifo();
    ecg_pkt_t *pkt;
    while ((pkt = k_fifo_get(acq_fifo, K_NO_WAIT)) != NULL) {
        svc_ecg_acq_free_pkt(pkt);
    }

    return 0;
}

int svc_ecg_ble_start_advertising(void)
{
    int ret = drv_ble_adv_start();
    if (ret != 0) {
        LOG_ERR("Advertising start failed");
        return -1;
    }

    LOG_INF("Advertising started");
    return 0;
}

bool svc_ecg_ble_is_connected(void)
{
    return drv_ble_is_connected();
}

void svc_ecg_ble_set_device_status(uint8_t status)
{
    drv_ble_set_device_status(status);
}

int svc_ecg_ble_send_response(const uint8_t *data, uint16_t len)
{
    return drv_ble_send_response(data, len);
}

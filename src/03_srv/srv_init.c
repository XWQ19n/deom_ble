/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file srv_init.c
 * @brief SRV Layer Initialization - SRV 层初始化实现
 *
 * 链式初始化：DRV init → BLE 服务 → 采集服务 → 存储服务。
 * APP 层调用 srv_init() 即可完成底层到服务层的全部初始化。
 */

#include <zephyr/logging/log.h>

#include "03_srv/srv_init.h"
#include "04_drv/drv_init.h"
#include "03_srv/svc_ecg_ble.h"
#include "03_srv/svc_ecg_acq.h"
#include "03_srv/svc_storage.h"

LOG_MODULE_REGISTER(srv_init, CONFIG_LOG_DEFAULT_LEVEL);

int srv_init(void)
{
    int err;

    LOG_INF("=== SRV Layer Init ===");

    /* DRV 层初始化（含 HAL 外设 + 设备） */
    err = drv_init();
    if (err) {
        LOG_ERR("DRV init failed: %d", err);
        return err;
    }

    /* BLE 发送服务初始化（内含 BLE 协议栈 + TX 线程） */
    /* 注意：BLE 回调由 APP 层通过 app_ecg_monitor_init() 注册，
     * 此处跳过 BLE init，由 APP 层直接调 svc_ecg_ble_init 注册回调 */

    /* ECG 采集服务初始化 */
    err = svc_ecg_acq_init();
    if (err) {
        LOG_ERR("ECG acquisition init failed: %d", err);
        return err;
    }

    /* 存储服务初始化 */
    err = svc_storage_init();
    if (err) {
        LOG_ERR("Storage init failed: %d", err);
        return err;
    }

    LOG_INF("=== SRV Layer Init Complete ===");
    return 0;
}

int srv_ble_start_advertising(void)
{
    return svc_ecg_ble_start_advertising();
}

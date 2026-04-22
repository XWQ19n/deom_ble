/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file app_init.c
 * @brief APP Layer Initialization - APP 层初始化实现
 *
 * 链式初始化：SRV init → APP 业务初始化。
 * ENT 层调用 app_init() 即可完成从 HAL 到 APP 的全部初始化。
 */

#include <zephyr/logging/log.h>

#include "02_app/app_init.h"
#include "02_app/app_ecg_monitor.h"
#include "03_srv/srv_init.h"
#include "03_srv/svc_ecg_ble.h"

LOG_MODULE_REGISTER(app_init, CONFIG_LOG_DEFAULT_LEVEL);

int app_init(void)
{
    int err;
    LOG_INF("=== APP Layer Init ===");

    /* SRV 层初始化（含 DRV → HAL 链式初始化） */
    err = srv_init();
    if (err) {
        LOG_ERR("SRV init failed: %d", err);
        return err;
    }

    /* APP 层：ECG 监护业务初始化（注册 BLE 回调） */
    err = app_ecg_monitor_init();
    if (err) {
        LOG_ERR("ECG monitor init failed: %d", err);
        return err;
    }

    LOG_INF("=== APP Layer Init Complete ===");
    return 0;
}

int app_start(void)
{
    /* 启动 BLE 广播 */
    int err = srv_ble_start_advertising();
    if (err) {
        LOG_ERR("BLE advertising start failed: %d", err);
        return err;
    }

    LOG_INF("=== ECG Monitor Ready ===");
    return 0;
}

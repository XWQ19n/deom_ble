/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file ent_main.c
 * @brief System Entry Point - 系统入口
 *
 * ENT 入口层职责：
 *   1. 调用 app_init() 完成全系统初始化（链式：APP→SRV→DRV→HAL）
 *   2. 调用 app_start() 启动业务（BLE 广播）
 *   3. 进入低功耗主循环
 *
 * OTA 镜像确认由 CONFIG_NCS_SAMPLE_MCUMGR_BT_OTA_DFU_VALIDATION 自动处理，
 * 无需手动调用 boot_set_confirmed()。
 *
 * 初始化链路：
 *   main() [ENT]
 *     └→ app_init() [APP]
 *         └→ srv_init() [SRV]
 *             └→ drv_init() [DRV]
 *                 └→ drv_board_init() → hal_gpio/spi/i2c [HAL]
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "02_app/app_init.h"
#include "00_common/app_config.h"

LOG_MODULE_REGISTER(ent_main, CONFIG_LOG_DEFAULT_LEVEL);

int main(void)
{
    int err;
    LOG_INF("=== ECG Monitor Starting ===");
    LOG_INF("FW: %s | HW: %s", APP_FW_VERSION, APP_HW_VERSION);

    /* ===== APP 层初始化（链式：APP → SRV → DRV → HAL） ===== */
    err = app_init();
    if (err) {
        LOG_ERR("System init failed: %d", err);
        return err;
    }

    /* ===== 启动应用 ===== */
    err = app_start();
    if (err) {
        LOG_ERR("App start failed: %d", err);
        return err;
    }

    /* ===== 主循环 - 低功耗等待 ===== */
    while (1) {
        k_sleep(K_FOREVER);
    }

    return 0;
}

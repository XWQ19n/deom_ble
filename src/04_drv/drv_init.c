/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_init.c
 * @brief DRV Layer Initialization - DRV 层初始化实现
 *
 * 链式初始化：DRV 层负责调用 HAL 外设初始化 + 设备初始化。
 * SRV 层调用 drv_init() 即可完成底层硬件和设备初始化。
 */

#include <zephyr/logging/log.h>

#include "04_drv/drv_init.h"
#include "04_drv/drv_board.h"

LOG_MODULE_REGISTER(drv_init, CONFIG_LOG_DEFAULT_LEVEL);

int drv_init(void)
{
    LOG_INF("=== DRV Layer Init ===");

    /* 板级初始化（内含 HAL 外设 + LH001-91 + I2C 设备） */
    int err = drv_board_init();
    if (err) {
        LOG_ERR("Board init failed: %d", err);
        return err;
    }

    LOG_INF("=== DRV Layer Init Complete ===");
    return 0;
}

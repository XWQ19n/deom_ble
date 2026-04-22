/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_board.h
 * @brief Board-Level Initialization Interface - 板级初始化接口
 *
 * DRV 层板级初始化，协调 HAL 外设初始化和设备初始化。
 * 由 DRV init 链调用，上层通过 drv_init() 间接使用。
 */

#ifndef DRV_BOARD_H
#define DRV_BOARD_H

/**
 * @brief 板级初始化
 *
 * 初始化 GPIO、SPI、I2C 总线和 LH001-91 ECG AFE。
 * 必须在使用任何 HAL 函数前调用。
 *
 * @return 0 成功
 * @return negative 错误码
 */
int drv_board_init(void);

#endif /* DRV_BOARD_H */

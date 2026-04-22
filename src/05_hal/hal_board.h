/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file hal_board.h
 * @brief Board-Level Pin Definitions - 板级引脚定义
 *
 * 集中定义板级引脚编号，供 HAL 和 DRV 层使用。
 * 板级初始化接口见 drv/drv_board.h。
 *
 * LH001-91 SPI 数据线 (SPI3):
 *   P0.11 → SPI SCLK
 *   P0.12 → SPI MOSI (DIN)
 *   P0.13 → SPI MISO (DOUT)
 *   P0.14 → SPI CS
 *
 * LH001-91 控制与状态线 (GPIO Port 1):
 *   P1.00 → DRDY
 *   P1.01 → LO+
 *   P1.02 → LO-
 *   P1.03 → START
 *   P1.04 → RESET
 *
 * I2C1 (LIS2DH12 / 电源管理芯片):
 *   P0.28 → SDA
 *   P0.29 → SCL
 *   P0.30 → INT1
 */

#ifndef HAL_BOARD_H
#define HAL_BOARD_H

#include <stdint.h>

/* ============================================================================
 * SPI3 Pins (LH001-91) - SPI 引脚
 * 注意: CS 由设备树 cs-gpios 管理，SCLK/MOSI/MISO 由 pinctrl 管理
 * ============================================================================ */

#define PIN_SPI_CS      14   /* P0.14 → CS   (SPI 片选, 设备树管理) */
#define PIN_SPI_SCLK    11   /* P0.11 → SCLK (SPI 时钟, pinctrl 管理) */
#define PIN_SPI_MOSI    12   /* P0.12 → DIN  (SPI 主出从入, pinctrl 管理) */
#define PIN_SPI_MISO    13   /* P0.13 → DOUT (SPI 主入从出, pinctrl 管理) */

/* ============================================================================
 * LH001-91 Control & Status Pins (GPIO Port 1)
 * ============================================================================ */

#define PIN_DRDY         0   /* P1.00 → DRDY  (数据就绪中断，下降沿触发) */
#define PIN_LO_PLUS      1   /* P1.01 → LO+   (导联脱落正极检测) */
#define PIN_LO_MINUS     2   /* P1.02 → LO-   (导联脱落负极检测) */
#define PIN_START        3   /* P1.03 → START (启动采集控制) */
#define PIN_RESET        4   /* P1.04 → RESET (芯片复位，低电平有效) */

/**
 * @brief 检查 GPIO 端口是否就绪
 *
 * @return 0 就绪
 * @return negative 未就绪
 */
int hal_gpio_check_ready(void);

#endif /* HAL_BOARD_H */

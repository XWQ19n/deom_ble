/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file hal_spi.h
 * @brief SPI Abstract Interface - SPI 硬件抽象接口
 *
 * 定义 SPI 总线的统一操作接口。
 * 平台切换时只需替换驱动层实现，上层代码无需改动。
 *
 * @usage:
 *   hal_spi_init();
 *   hal_spi_cs_assert();
 *   hal_spi_transfer(tx_buf, rx_buf, len);
 *   hal_spi_cs_release();
 */

#ifndef HAL_SPI_H
#define HAL_SPI_H

#include "00_common/common.h"

/**
 * @brief 初始化 SPI 总线
 *
 * 配置 SPI 时钟、引脚复用、传输参数（mode/frequency/bit_order）。
 * 必须在使用其他 SPI 函数前调用。
 *
 * @return HAL_OK 成功
 * @return HAL_ERROR 硬件初始化失败
 */
hal_status_t hal_spi_init(void);

/**
 * @brief SPI 全双工传输
 *
 * 同时发送和接收数据。tx_buf 和 rx_buf 可为 NULL。
 *
 * @param tx_buf 发送缓冲区（NULL 时自动发送 0xFF）
 * @param rx_buf 接收缓冲区（NULL 时忽略接收数据）
 * @param len    传输字节长度
 *
 * @return HAL_OK 成功
 * @return HAL_ERROR 传输失败
 */
hal_status_t hal_spi_transfer(const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t len);

/**
 * @brief 拉低 CS 引脚（选中从设备）
 */
void hal_spi_cs_assert(void);

/**
 * @brief 拉高 CS 引脚（释放从设备）
 */
void hal_spi_cs_release(void);

#endif /* HAL_SPI_H */

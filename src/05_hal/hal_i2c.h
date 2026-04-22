/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file hal_i2c.h
 * @brief I2C Abstraction Layer - I2C 硬件抽象接口
 *
 * 定义 I2C 总线的统一操作接口，使上层不依赖具体平台实现。
 * 换芯片时只需替换 driver/drv_i2c_zephyr.c。
 */

#ifndef HAL_I2C_H
#define HAL_I2C_H

#include "00_common/common.h"

/* ============================================================================
 * I2C Initialization - I2C 初始化
 * ============================================================================ */

/**
 * @brief 初始化 I2C 总线
 *
 * @return HAL_OK 成功
 *         HAL_ERROR 失败
 */
hal_status_t hal_i2c_init(void);

/* ============================================================================
 * I2C Transfer - I2C 数据传输
 * ============================================================================ */

/**
 * @brief I2C 写入数据
 *
 * @param addr  从机地址 (7-bit)
 * @param data  写入数据缓冲区
 * @param len   写入数据长度
 * @return HAL_OK 成功
 *         HAL_ERROR 失败
 */
hal_status_t hal_i2c_write(uint8_t addr, const uint8_t *data, uint16_t len);

/**
 * @brief I2C 读取数据
 *
 * @param addr  从机地址 (7-bit)
 * @param buf   读取数据缓冲区
 * @param len   读取数据长度
 * @return HAL_OK 成功
 *         HAL_ERROR 失败
 */
hal_status_t hal_i2c_read(uint8_t addr, uint8_t *buf, uint16_t len);

/**
 * @brief I2C 写入后读取 (常见寄存器读取模式)
 *
 * 先写入寄存器地址，然后重新发起读取。
 *
 * @param addr    从机地址 (7-bit)
 * @param wr_data 写入数据 (通常为寄存器地址)
 * @param wr_len  写入数据长度
 * @param rd_buf  读取数据缓冲区
 * @param rd_len  读取数据长度
 * @return HAL_OK 成功
 *         HAL_ERROR 失败
 */
hal_status_t hal_i2c_write_read(uint8_t addr,
                                 const uint8_t *wr_data, uint16_t wr_len,
                                 uint8_t *rd_buf, uint16_t rd_len);

/**
 * @brief I2C 检查设备是否就绪
 *
 * @param addr 从机地址 (7-bit)
 * @return true 设备就绪
 *         false 设备无响应
 */
bool hal_i2c_device_ready(uint8_t addr);

#endif /* HAL_I2C_H */

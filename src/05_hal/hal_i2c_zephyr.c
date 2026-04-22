/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_i2c_zephyr.c
 * @brief I2C Driver Implementation for nRF52840 (Zephyr)
 *
 * 基于 Zephyr I2C 驱动 API 实现 hal_i2c.h 接口。
 * 换芯片时只需替换此文件，上层代码无需改动。
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>

#include "05_hal/hal_i2c.h"

LOG_MODULE_REGISTER(hal_i2c, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Static Variables - 静态变量
 * ============================================================================ */

/** @brief Zephyr I2C 设备实例 (I2C1) */
static const struct device *i2c_dev;

/* ============================================================================
 * HAL Interface Implementation - HAL 接口实现
 * ============================================================================ */

hal_status_t hal_i2c_init(void)
{
    i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c1));
    if (!device_is_ready(i2c_dev)) {
        LOG_ERR("I2C device not ready");
        return HAL_ERROR;
    }

    LOG_INF("I2C initialized");
    return HAL_OK;
}

hal_status_t hal_i2c_write(uint8_t addr, const uint8_t *data, uint16_t len)
{
    int err = i2c_write(i2c_dev, data, len, addr);
    if (err) {
        LOG_ERR("I2C write failed (addr=0x%02x): %d", addr, err);
        return HAL_ERROR;
    }
    return HAL_OK;
}

hal_status_t hal_i2c_read(uint8_t addr, uint8_t *buf, uint16_t len)
{
    int err = i2c_read(i2c_dev, buf, len, addr);
    if (err) {
        LOG_ERR("I2C read failed (addr=0x%02x): %d", addr, err);
        return HAL_ERROR;
    }
    return HAL_OK;
}

hal_status_t hal_i2c_write_read(uint8_t addr,
                                 const uint8_t *wr_data, uint16_t wr_len,
                                 uint8_t *rd_buf, uint16_t rd_len)
{
    int err = i2c_write_read(i2c_dev, addr, wr_data, wr_len, rd_buf, rd_len);
    if (err) {
        LOG_ERR("I2C write_read failed (addr=0x%02x): %d", addr, err);
        return HAL_ERROR;
    }
    return HAL_OK;
}

bool hal_i2c_device_ready(uint8_t addr)
{
    /* 尝试零字节写入来探测设备 */
    int err = i2c_write(i2c_dev, NULL, 0, addr);
    return (err == 0);
}

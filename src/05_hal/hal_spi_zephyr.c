/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_spi_zephyr.c
 * @brief SPI Driver Implementation for nRF52840 (Zephyr)
 *
 * 基于 Zephyr SPI 驱动 API 实现 hal_spi.h 接口。
 * 换芯片时只需替换此文件，上层代码无需改动。
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

#include "05_hal/hal_spi.h"
#include "05_hal/hal_board.h"

LOG_MODULE_REGISTER(hal_spi, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Static Variables - 静态变量
 * ============================================================================ */

/** @brief Zephyr SPI 设备实例 */
static const struct device *spi_dev;

/** @brief CS 引脚的 GPIO 描述符（从 spi3 节点的 cs-gpios 获取） */
static const struct gpio_dt_spec cs_gpio = GPIO_DT_SPEC_GET(DT_NODELABEL(spi3), cs_gpios);

/** @brief SPI 配置（mode 0, MSB first, 2MHz, 8-bit） */
static struct spi_config spi_cfg;

/* ============================================================================
 * HAL Interface Implementation - HAL 接口实现
 * ============================================================================ */

hal_status_t hal_spi_init(void)
{
    int err;

    /* 获取 SPI3 设备实例 */
    spi_dev = DEVICE_DT_GET(DT_NODELABEL(spi3));
    if (!device_is_ready(spi_dev)) {
        LOG_ERR("SPI device not ready");
        return HAL_ERROR;
    }

    /* 检查 CS GPIO 是否就绪 */
    if (!device_is_ready(cs_gpio.port)) {
        LOG_ERR("SPI CS GPIO not ready");
        return HAL_ERROR;
    }

    /* 配置 CS 引脚为输出，默认高电平（未选中，GPIO_ACTIVE_LOW 下 INACTIVE=物理HIGH） */
    err = gpio_pin_configure_dt(&cs_gpio, GPIO_OUTPUT_INACTIVE);
    if (err) {
        LOG_ERR("CS GPIO config failed: %d", err);
        return HAL_ERROR;
    }

    /* SPI 配置: Mode 0 (CPOL=0, CPHA=0), MSB first, 8-bit, 2MHz
     * 注: 实际 SPI Mode 需根据 LH001-91 数据手册确认
     */
    spi_cfg.frequency = 2000000;
    spi_cfg.operation = SPI_OP_MODE_MASTER   |
                        SPI_TRANSFER_MSB     |
                        SPI_WORD_SET(8)      |
                        SPI_LINES_SINGLE;
    spi_cfg.cs.delay = 0;

    LOG_INF("SPI initialized (2MHz, Mode 0)");
    return HAL_OK;
}

hal_status_t hal_spi_transfer(const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t len)
{
    int err;
    struct spi_buf tx_spi_buf;
    struct spi_buf rx_spi_buf;
    struct spi_buf_set tx_set;
    struct spi_buf_set rx_set;

    /* 准备发送缓冲区 */
    tx_spi_buf.buf = (void *)tx_buf;
    tx_spi_buf.len = len;
    tx_set.buffers = &tx_spi_buf;
    tx_set.count = 1;

    /* 准备接收缓冲区 */
    rx_spi_buf.buf = rx_buf;
    rx_spi_buf.len = len;
    rx_set.buffers = &rx_spi_buf;
    rx_set.count = 1;

    err = spi_transceive(spi_dev, &spi_cfg,
                         tx_buf ? &tx_set : NULL,
                         rx_buf ? &rx_set : NULL);
    if (err) {
        LOG_ERR("SPI transfer failed: %d", err);
        return HAL_ERROR;
    }

    return HAL_OK;
}

void hal_spi_cs_assert(void)
{
    gpio_pin_set_dt(&cs_gpio, 1);
}

void hal_spi_cs_release(void)
{
    gpio_pin_set_dt(&cs_gpio, 0);
}

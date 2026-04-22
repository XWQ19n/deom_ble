/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_lh00191.c
 * @brief LH001-91 ECG AFE driver
 *
 * 通过 HAL 层 SPI/GPIO 接口驱动 LH001-91，实现 `drv_afe_*` 接口。
 * 当前寄存器配置仍待结合数据手册补齐。
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "04_drv/drv_lh00191.h"
#include "05_hal/hal_spi.h"
#include "05_hal/hal_gpio.h"
#include "05_hal/hal_board.h"

LOG_MODULE_REGISTER(drv_lh00191, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * LH001-91 register placeholders
 * ========================================================================== */

/* TODO: 根据 LH001-91 数据手册填写以下寄存器地址和命令值 */
/* #define LH00191_REG_CONFIG1    0x01 */
/* #define LH00191_REG_CONFIG2    0x02 */
/* #define LH00191_REG_CHSET      0x03 */
/* #define LH00191_CMD_RDATA      0x10 */
/* #define LH00191_CMD_SDATAC     0x11 */
/* #define LH00191_CMD_RDATAC     0x12 */
/* #define LH00191_CMD_STOP       0x00 */
/* #define LH00191_CMD_START      0x08 */
/* #define LH00191_CMD_RESET      0x06 */

/* ============================================================================
 * Internal helpers
 * ========================================================================== */

/**
 * @brief 读取 24-bit 样点并做符号扩展
 *
 * @param[out] sample 输出样点值
 * @return 0 成功
 * @return -1 SPI 失败
 */
static int read_24bit_sample(int32_t *sample)
{
    uint8_t rx[3];
    hal_status_t ret;

    hal_spi_cs_assert();
    ret = hal_spi_transfer(NULL, rx, 3);
    hal_spi_cs_release();

    if (ret != HAL_OK) {
        return -1;
    }

    *sample = (int32_t)(((uint32_t)rx[0] << 16) |
                        ((uint32_t)rx[1] << 8)  |
                         (uint32_t)rx[2]);
    if (*sample & 0x800000) {
        *sample |= 0xFF000000;
    }

    return 0;
}

/* ============================================================================
 * Public API
 * ========================================================================== */

int drv_afe_init(void)
{
    LOG_INF("LH001-91 initializing...");

    hal_gpio_write(PIN_RESET, 0);
    k_msleep(1);
    hal_gpio_write(PIN_RESET, 1);
    k_msleep(10);

    /*
     * TODO: 根据 LH001-91 数据手册补齐寄存器初始化流程。
     * 典型步骤包括：
     * 1. 发送 SDATAC，退出连续读模式
     * 2. 配置速率、参考电压、增益等寄存器
     * 3. 开启 lead-off 检测
     */

    LOG_INF("LH001-91 init complete (registers pending datasheet)");
    return 0;
}

int drv_afe_read_sample(int32_t *sample)
{
    if (!sample) {
        return -1;
    }

    return read_24bit_sample(sample);
}

int drv_afe_reset(void)
{
    LOG_INF("LH001-91 software reset");

    hal_gpio_write(PIN_START, 0);
    hal_gpio_write(PIN_RESET, 0);
    k_msleep(1);
    hal_gpio_write(PIN_RESET, 1);
    k_msleep(10);

    /* TODO: 根据 LH001-91 数据手册补齐复位后的寄存器重配置 */
    return 0;
}

int drv_afe_set_sample_rate(uint8_t rate)
{
    LOG_INF("Set sample rate: %s", rate == 0 ? "250Hz" : "500Hz");

    /* TODO: 根据 LH001-91 数据手册写采样率寄存器 */
    return 0;
}

int drv_afe_start_convert(void)
{
    LOG_INF("LH001-91 start conversion");
    hal_gpio_write(PIN_START, 1);
    return 0;
}

int drv_afe_stop_convert(void)
{
    LOG_INF("LH001-91 stop conversion");
    hal_gpio_write(PIN_START, 0);
    return 0;
}

uint8_t drv_afe_get_lead_status(void)
{
    uint8_t status = 0;

    if (hal_gpio_read(PIN_LO_PLUS)) {
        status |= 0x01;
    }
    if (hal_gpio_read(PIN_LO_MINUS)) {
        status |= 0x02;
    }

    return status;
}

uint8_t drv_afe_get_drdy_pin(void)
{
    return PIN_DRDY;
}

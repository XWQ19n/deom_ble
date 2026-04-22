/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_board.c
 * @brief Board-Level Initialization - 板级初始化实现
 *
 * 集中管理板级硬件初始化：
 *   1. GPIO 端口就绪检查
 *   2. SPI3 总线初始化 (LH001-91)
 *   3. LH001-91 控制与状态引脚初始化
 *   4. LH001-91 ECG AFE 初始化
 *   5. I2C1 总线初始化 + LIS2DH12 自检
 *   6. WS2812 RGB LED 初始化
 *
 * 换板子时修改此文件和设备树 overlay。
 * 应用层通过 drv_init() → drv_board_init() 调用，无需直接接触 HAL 接口。
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "04_drv/drv_board.h"
#include "05_hal/hal_board.h"
#include "05_hal/hal_spi.h"
#include "05_hal/hal_gpio.h"
#include "05_hal/hal_i2c.h"
#include "04_drv/drv_lh00191.h"
#include "04_drv/drv_ws2812.h"

LOG_MODULE_REGISTER(drv_board, CONFIG_LOG_DEFAULT_LEVEL);

/* LIS2DH12 I2C 地址和 WHO_AM_I 寄存器 */
#define LIS2DH12_I2C_ADDR    0x18
#define LIS2DH12_WHO_AM_I    0x0F
#define LIS2DH12_CHIP_ID     0x33

/* ============================================================================
 * I2C Self-Test - I2C 自检 (LIS2DH12 WHO_AM_I)
 * ============================================================================ */

static int i2c_lis2dh12_test(void)
{
    /* 读 WHO_AM_I 寄存器 (0x0F) */
    uint8_t reg = LIS2DH12_WHO_AM_I;
    uint8_t chip_id = 0;
    hal_status_t ret = hal_i2c_write_read(LIS2DH12_I2C_ADDR,
                                           &reg, 1, &chip_id, 1);
    if (ret != HAL_OK) {
        LOG_ERR("I2C read WHO_AM_I failed");
        return -1;
    }

    if (chip_id == LIS2DH12_CHIP_ID) {
        LOG_INF("I2C self-test: LIS2DH12 detected (WHO_AM_I=0x%02x)", chip_id);
        return 0;
    } else {
        LOG_ERR("I2C self-test: unexpected chip ID 0x%02x (expected 0x%02x)",
                chip_id, LIS2DH12_CHIP_ID);
        return -1;
    }
}

/* ============================================================================
 * Board Initialization - 板级初始化
 * ============================================================================ */

int drv_board_init(void)
{
    int err;

    LOG_INF("Board init: nRF52840");

    /* 检查 GPIO 端口就绪 */
    err = hal_gpio_check_ready();
    if (err) {
        LOG_ERR("GPIO ports not ready");
        return err;
    }

    /* 初始化 SPI3 总线 (LH001-91) */
    hal_status_t ret = hal_spi_init();
    if (ret != HAL_OK) {
        LOG_ERR("SPI init failed");
        return -1;
    }

    /* 初始化 LH001-91 控制引脚（输出） */
    hal_gpio_init(PIN_RESET, HAL_GPIO_DIR_OUTPUT, HAL_GPIO_PULL_NONE);
    hal_gpio_init(PIN_START, HAL_GPIO_DIR_OUTPUT, HAL_GPIO_PULL_NONE);
    hal_gpio_write(PIN_RESET, 1);  /* RESET 默认高（不复位） */
    hal_gpio_write(PIN_START, 0);  /* START 默认低（不采集） */

    /* 初始化 LH001-91 状态输入引脚 */
    hal_gpio_init(PIN_DRDY,    HAL_GPIO_DIR_INPUT, HAL_GPIO_PULL_UP);
    hal_gpio_init(PIN_LO_PLUS, HAL_GPIO_DIR_INPUT, HAL_GPIO_PULL_UP);
    hal_gpio_init(PIN_LO_MINUS, HAL_GPIO_DIR_INPUT, HAL_GPIO_PULL_UP);

    /* 初始化 LH001-91 ECG AFE */
    err = drv_afe_init();
    if (err) {
        LOG_ERR("LH001-91 init failed: %d", err);
        return err;
    }

    /* 初始化 I2C1 总线 */
    ret = hal_i2c_init();
    if (ret != HAL_OK) {
        LOG_ERR("I2C init failed");
        return -1;
    }

    /* I2C 自检 (LIS2DH12) */
    err = i2c_lis2dh12_test();
    if (err) {
        LOG_WRN("I2C LIS2DH12 test failed");
    }

    /* 初始化 WS2812 RGB LED */
    err = drv_ws2812_init();
    if (err) {
        LOG_WRN("WS2812 init failed");
    } else {
        /* 上电测试：绿色闪烁确认硬件连接 */
        drv_ws2812_set_color(0, 50, 0);
        drv_ws2812_update();
        k_msleep(500);
        drv_ws2812_set_color(0, 0, 0);
        drv_ws2812_update();
    }

    LOG_INF("Board init complete");
    return 0;
}

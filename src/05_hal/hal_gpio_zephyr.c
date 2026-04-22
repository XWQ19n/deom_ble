/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_gpio_zephyr.c
 * @brief GPIO Driver Implementation for nRF52840 (Zephyr)
 *
 * 基于 Zephyr GPIO 驱动 API 实现 hal_gpio.h 接口。
 * 换芯片时只需替换此文件。
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

#include "05_hal/hal_gpio.h"
#include "05_hal/hal_board.h"

LOG_MODULE_REGISTER(hal_gpio, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Pin Descriptor - 引脚描述符
 * ============================================================================ */

/**
 * @brief 引脚描述符，将逻辑引脚号映射到 Zephyr GPIO 设备和物理引脚号
 */
typedef struct {
    const struct device *port;  /* GPIO 端口设备 */
    gpio_pin_t          pin;    /* 引脚号 */
} pin_desc_t;

/* GPIO 端口设备（静态初始化，无需 drv_gpio_early_init） */
static const struct device *const gpio0 = DEVICE_DT_GET(DT_NODELABEL(gpio0));
static const struct device *const gpio1 = DEVICE_DT_GET(DT_NODELABEL(gpio1));

/* 中断回调管理 */
#define MAX_GPIO_CB  8

static struct gpio_callback cb_data[MAX_GPIO_CB];
static hal_gpio_isr_t       user_isr[MAX_GPIO_CB];
static void                *user_data[MAX_GPIO_CB];
static uint8_t              cb_count;

/* ============================================================================
 * Internal Helpers - 内部辅助函数
 * ============================================================================ */

/**
 * @brief 获取引脚描述符
 *
 * @param pin 逻辑引脚号 (PIN_xxx)
 * @return 引脚描述符指针，无效引脚返回 NULL
 */
static const pin_desc_t get_pin_desc(uint8_t pin)
{
    pin_desc_t desc;

    switch (pin) {
    /* Port 0 引脚 */
    case PIN_SPI_CS:     desc.port = gpio0; desc.pin = PIN_SPI_CS;     break;
    case PIN_SPI_SCLK:   desc.port = gpio0; desc.pin = PIN_SPI_SCLK;   break;
    case PIN_SPI_MOSI:   desc.port = gpio0; desc.pin = PIN_SPI_MOSI;   break;
    case PIN_SPI_MISO:   desc.port = gpio0; desc.pin = PIN_SPI_MISO;   break;
    /* Port 1 引脚 */
    case PIN_DRDY:       desc.port = gpio1; desc.pin = PIN_DRDY;       break;
    case PIN_LO_PLUS:    desc.port = gpio1; desc.pin = PIN_LO_PLUS;    break;
    case PIN_LO_MINUS:   desc.port = gpio1; desc.pin = PIN_LO_MINUS;   break;
    case PIN_START:      desc.port = gpio1; desc.pin = PIN_START;      break;
    case PIN_RESET:      desc.port = gpio1; desc.pin = PIN_RESET;      break;
    default:
        desc.port = NULL;
        desc.pin = 0;
        break;
    }

    return desc;
}

/** @brief 将 hal_gpio_pull_t 映射到 Zephyr gpio_flags_t */
static gpio_flags_t hal_pull_to_zephyr(hal_gpio_pull_t pull)
{
    switch (pull) {
    case HAL_GPIO_PULL_UP:    return GPIO_PULL_UP;
    case HAL_GPIO_PULL_DOWN:  return GPIO_PULL_DOWN;
    default:                  return 0;
    }
}

/** @brief 将 hal_gpio_dir_t + pull 映射到 Zephyr gpio_flags_t */
static gpio_flags_t hal_dir_to_zephyr(hal_gpio_dir_t dir, hal_gpio_pull_t pull)
{
    gpio_flags_t flags = 0;

    if (dir == HAL_GPIO_DIR_INPUT) {
        flags = GPIO_INPUT;
    } else {
        flags = GPIO_OUTPUT;
    }

    flags |= hal_pull_to_zephyr(pull);
    return flags;
}

/** @brief 将 hal_gpio_edge_t 映射到 Zephyr 中断标志 */
static gpio_flags_t hal_edge_to_zephyr(hal_gpio_edge_t edge)
{
    switch (edge) {
    case HAL_GPIO_EDGE_RISING:  return GPIO_INT_EDGE_RISING;
    case HAL_GPIO_EDGE_FALLING: return GPIO_INT_EDGE_FALLING;
    case HAL_GPIO_EDGE_BOTH:    return GPIO_INT_EDGE_BOTH;
    default:                    return GPIO_INT_DISABLE;
    }
}

/** @brief Zephyr GPIO 中断回调分发 */
static void gpio_isr_handler(const struct device *port,
                              struct gpio_callback *cb, uint32_t pins)
{
    /* 找到对应的回调索引 */
    for (int i = 0; i < cb_count; i++) {
        if (&cb_data[i] == cb && user_isr[i]) {
            /* 从 pins 位图提取引脚号 */
            int pin = 0;
            while (!(pins & BIT(pin))) { pin++; }
            user_isr[i]((uint8_t)pin, user_data[i]);
            return;
        }
    }
}

/* ============================================================================
 * HAL Interface Implementation - HAL 接口实现
 * ============================================================================ */

hal_status_t hal_gpio_init(uint8_t pin, hal_gpio_dir_t dir, hal_gpio_pull_t pull)
{
    pin_desc_t desc = get_pin_desc(pin);

    if (!desc.port) {
        LOG_ERR("Invalid pin: %d", pin);
        return HAL_INVALID;
    }

    if (!device_is_ready(desc.port)) {
        LOG_ERR("GPIO port not ready for pin %d", pin);
        return HAL_ERROR;
    }

    gpio_flags_t flags = hal_dir_to_zephyr(dir, pull);
    int err = gpio_pin_configure(desc.port, desc.pin, flags);
    if (err) {
        LOG_ERR("GPIO pin %d config failed: %d", pin, err);
        return HAL_ERROR;
    }

    return HAL_OK;
}

int hal_gpio_read(uint8_t pin)
{
    pin_desc_t desc = get_pin_desc(pin);

    if (!desc.port) {
        return -1;
    }

    return gpio_pin_get(desc.port, desc.pin);
}

void hal_gpio_write(uint8_t pin, int value)
{
    pin_desc_t desc = get_pin_desc(pin);

    if (!desc.port) {
        return;
    }

    gpio_pin_set(desc.port, desc.pin, value);
}

hal_status_t hal_gpio_register_isr(uint8_t pin, hal_gpio_edge_t edge,
                                    hal_gpio_isr_t callback, void *udata)
{
    pin_desc_t desc = get_pin_desc(pin);

    if (!desc.port || !callback) {
        return HAL_INVALID;
    }

    if (cb_count >= MAX_GPIO_CB) {
        LOG_ERR("No free GPIO callback slots");
        return HAL_ERROR;
    }

    int idx = cb_count;

    /* 配置中断触发方式 */
    gpio_flags_t int_flags = hal_edge_to_zephyr(edge);
    int err = gpio_pin_interrupt_configure(desc.port, desc.pin, int_flags);
    if (err) {
        LOG_ERR("GPIO ISR config failed for pin %d: %d", pin, err);
        return HAL_ERROR;
    }

    /* 注册回调 */
    gpio_init_callback(&cb_data[idx], gpio_isr_handler, BIT(desc.pin));
    gpio_add_callback(desc.port, &cb_data[idx]);

    user_isr[idx] = callback;
    user_data[idx] = udata;
    cb_count++;

    LOG_INF("GPIO ISR registered for pin %d (edge=%d)", pin, edge);
    return HAL_OK;
}

/* ============================================================================
 * Board Integration - 板级集成
 * ============================================================================ */

int hal_gpio_check_ready(void)
{
    if (!device_is_ready(gpio0) || !device_is_ready(gpio1)) {
        LOG_ERR("GPIO ports not ready");
        return -1;
    }
    return 0;
}

/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_gpio.c
 * @brief GPIO Device Driver - GPIO 设备驱动实现
 *
 * 封装 HAL GPIO 接口，供 SRV 层调用。
 * SRV 层不直接 include hal_gpio.h。
 */

#include <zephyr/logging/log.h>

#include "04_drv/drv_gpio.h"
#include "05_hal/hal_gpio.h"

LOG_MODULE_REGISTER(drv_gpio, CONFIG_LOG_DEFAULT_LEVEL);

static hal_gpio_edge_t map_edge(drv_gpio_edge_t edge)
{
    switch (edge) {
    case DRV_GPIO_EDGE_RISING:  return HAL_GPIO_EDGE_RISING;
    case DRV_GPIO_EDGE_FALLING: return HAL_GPIO_EDGE_FALLING;
    case DRV_GPIO_EDGE_BOTH:    return HAL_GPIO_EDGE_BOTH;
    default:                    return HAL_GPIO_EDGE_FALLING;
    }
}

int drv_gpio_register_isr(uint8_t pin, drv_gpio_edge_t edge,
                           drv_gpio_isr_t callback, void *user_data)
{
    hal_status_t ret = hal_gpio_register_isr(pin, map_edge(edge),
                                               (hal_gpio_isr_t)callback, user_data);
    return (ret == HAL_OK) ? 0 : -1;
}

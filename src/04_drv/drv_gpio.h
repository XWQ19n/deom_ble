/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_gpio.h
 * @brief GPIO Device Driver Interface - GPIO 设备驱动接口
 *
 * DRV 层 GPIO 封装，SRV 层通过此接口注册中断回调。
 * 内部调用 HAL GPIO 接口。
 */

#ifndef DRV_GPIO_H
#define DRV_GPIO_H

#include <stdint.h>

/** @brief GPIO 中断触发边沿 */
typedef enum {
    DRV_GPIO_EDGE_RISING,
    DRV_GPIO_EDGE_FALLING,
    DRV_GPIO_EDGE_BOTH,
} drv_gpio_edge_t;

/** @brief GPIO 中断回调函数类型 */
typedef void (*drv_gpio_isr_t)(uint8_t pin, void *user_data);

/**
 * @brief 注册 GPIO 中断回调
 *
 * @param pin       引脚编号 (hal_board.h 中定义)
 * @param edge      触发边沿
 * @param callback  中断回调函数
 * @param user_data 传递给回调的用户数据
 *
 * @return 0 成功, -1 失败
 */
int drv_gpio_register_isr(uint8_t pin, drv_gpio_edge_t edge,
                           drv_gpio_isr_t callback, void *user_data);

#endif /* DRV_GPIO_H */

/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file hal_gpio.h
 * @brief GPIO Abstract Interface - GPIO 硬件抽象接口
 *
 * 定义 GPIO 的统一操作接口，包括初始化、读写、中断注册。
 * 平台切换时只需替换驱动层实现。
 */

#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include "00_common/common.h"

/* ============================================================================
 * GPIO Types - GPIO 相关类型
 * ============================================================================ */

/** @brief GPIO 方向 */
typedef enum {
    HAL_GPIO_DIR_INPUT,
    HAL_GPIO_DIR_OUTPUT,
} hal_gpio_dir_t;

/** @brief GPIO 上下拉配置 */
typedef enum {
    HAL_GPIO_PULL_NONE,
    HAL_GPIO_PULL_UP,
    HAL_GPIO_PULL_DOWN,
} hal_gpio_pull_t;

/** @brief GPIO 中断触发边沿 */
typedef enum {
    HAL_GPIO_EDGE_NONE,
    HAL_GPIO_EDGE_RISING,
    HAL_GPIO_EDGE_FALLING,
    HAL_GPIO_EDGE_BOTH,
} hal_gpio_edge_t;

/** @brief GPIO 中断回调函数类型 */
typedef void (*hal_gpio_isr_t)(uint8_t pin, void *user_data);

/* ============================================================================
 * GPIO Interface - GPIO 操作接口
 * ============================================================================ */

/**
 * @brief 初始化 GPIO 引脚
 *
 * @param pin  引脚编号（由 hal_board.h 定义）
 * @param dir  输入/输出方向
 * @param pull 上下拉配置
 *
 * @return HAL_OK 成功
 * @return HAL_INVALID 引脚编号无效
 * @return HAL_ERROR 硬件配置失败
 */
hal_status_t hal_gpio_init(uint8_t pin, hal_gpio_dir_t dir, hal_gpio_pull_t pull);

/**
 * @brief 读取 GPIO 引脚电平
 *
 * @param pin 引脚编号
 * @return 0 低电平, 1 高电平, -1 错误
 */
int hal_gpio_read(uint8_t pin);

/**
 * @brief 写入 GPIO 引脚电平
 *
 * @param pin   引脚编号
 * @param value 0 低电平, 非0 高电平
 */
void hal_gpio_write(uint8_t pin, int value);

/**
 * @brief 注册 GPIO 中断回调
 *
 * @param pin       引脚编号
 * @param edge      触发边沿
 * @param callback  中断回调函数
 * @param user_data 传递给回调的用户数据
 *
 * @return HAL_OK 成功
 * @return HAL_INVALID 参数无效
 */
hal_status_t hal_gpio_register_isr(uint8_t pin, hal_gpio_edge_t edge,
                                    hal_gpio_isr_t callback, void *user_data);

#endif /* HAL_GPIO_H */

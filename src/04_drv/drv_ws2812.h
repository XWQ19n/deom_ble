/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_ws2812.h
 * @brief WS2812 RGB LED Driver Interface - WS2812 RGB LED 驱动接口
 *
 * DRV 层 WS2812 驱动，基于 Zephyr led_strip API。
 * 上层通过此接口控制 RGB LED 颜色。
 */

#ifndef DRV_WS2812_H
#define DRV_WS2812_H

#include <stdint.h>

/**
 * @brief 初始化 WS2812 LED
 *
 * 获取设备树中的 LED strip 设备引用，初始化为熄灭状态。
 *
 * @return 0 成功
 * @return -1 失败
 */
int drv_ws2812_init(void);

/**
 * @brief 设置 LED 颜色
 *
 * 设置内部 buffer 的 RGB 值，需调用 drv_ws2812_update() 推送到 LED。
 *
 * @param r 红色 (0-255)
 * @param g 绿色 (0-255)
 * @param b 蓝色 (0-255)
 */
void drv_ws2812_set_color(uint8_t r, uint8_t g, uint8_t b);

/**
 * @brief 推送颜色到 LED
 *
 * 将内部 buffer 的颜色通过 SPI 发送到 WS2812。
 *
 * @return 0 成功
 * @return -1 失败
 */
int drv_ws2812_update(void);

#endif /* DRV_WS2812_H */

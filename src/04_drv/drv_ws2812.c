/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_ws2812.c
 * @brief WS2812 RGB LED Driver - WS2812 RGB LED 驱动实现
 *
 * 基于 Zephyr 原生 led_strip API，通过 SPI2 生成 NRZ 时序驱动 WS2812。
 * Zephyr 驱动即 HAL 层，本文件是 DRV 层薄封装。
 */

#include <zephyr/kernel.h>
#include <zephyr/drivers/led_strip.h>
#include <zephyr/logging/log.h>

#include "04_drv/drv_ws2812.h"

LOG_MODULE_REGISTER(drv_ws2812, CONFIG_LOG_DEFAULT_LEVEL);

/* 从设备树获取 WS2812 设备 */
#define WS2812_NODE DT_NODELABEL(ws2812)

/* LED 数量（与设备树 chain-length 一致） */
#define STRIP_LENGTH DT_PROP(WS2812_NODE, chain_length)

static const struct device *led_dev;
static struct led_rgb pixels[STRIP_LENGTH];

int drv_ws2812_init(void)
{
    led_dev = DEVICE_DT_GET(WS2812_NODE);
    if (!device_is_ready(led_dev)) {
        LOG_ERR("WS2812 device not ready");
        return -1;
    }

    /* 初始化为熄灭 */
    memset(pixels, 0, sizeof(pixels));
    led_strip_update_rgb(led_dev, pixels, STRIP_LENGTH);

    LOG_INF("WS2812 initialized (%d LED)", STRIP_LENGTH);
    return 0;
}

void drv_ws2812_set_color(uint8_t r, uint8_t g, uint8_t b)
{
    pixels[0].r = r;
    pixels[0].g = g;
    pixels[0].b = b;
}

int drv_ws2812_update(void)
{
    if (!led_dev) {
        return -1;
    }

    int ret = led_strip_update_rgb(led_dev, pixels, STRIP_LENGTH);
    if (ret) {
        LOG_ERR("WS2812 update failed: %d", ret);
        return -1;
    }

    return 0;
}

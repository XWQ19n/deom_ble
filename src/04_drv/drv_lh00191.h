/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_lh00191.h
 * @brief ECG AFE device driver interface
 *
 * DRV 层 AFE 驱动接口，由 `drv_lh00191.c` 实现。
 * SRV 层和 DRV 内部通过这个接口访问 ECG AFE 功能。
 */

#ifndef DRV_LH00191_H
#define DRV_LH00191_H

#include <stdint.h>

/**
 * @brief 初始化 ECG AFE 芯片
 *
 * @return 0 成功
 * @return negative 失败
 */
int drv_afe_init(void);

/**
 * @brief 读取一个 ECG 样点
 *
 * @param[out] sample 24-bit 有符号样点值
 * @return 0 成功
 * @return negative 失败
 */
int drv_afe_read_sample(int32_t *sample);

/**
 * @brief 设置采样率
 *
 * @param rate `0x00=250Hz`, `0x01=500Hz`
 * @return 0 成功
 */
int drv_afe_set_sample_rate(uint8_t rate);

/**
 * @brief 启动连续采样
 *
 * @return 0 成功
 */
int drv_afe_start_convert(void);

/**
 * @brief 停止连续采样
 *
 * @return 0 成功
 */
int drv_afe_stop_convert(void);

/**
 * @brief 获取导联脱落状态
 *
 * @return 状态字节，`bit0=LO+`，`bit1=LO-`
 */
uint8_t drv_afe_get_lead_status(void);

/**
 * @brief 软件复位 AFE 芯片
 *
 * @return 0 成功
 */
int drv_afe_reset(void);

/**
 * @brief 获取 DRDY 引脚编号
 *
 * @return DRDY 引脚编号
 */
uint8_t drv_afe_get_drdy_pin(void);

#endif /* DRV_LH00191_H */

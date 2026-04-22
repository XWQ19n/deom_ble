/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_init.h
 * @brief DRV Layer Initialization - DRV 层初始化接口
 *
 * DRV 层链式初始化入口，SRV 层通过此接口初始化 DRV + HAL。
 */

#ifndef DRV_INIT_H
#define DRV_INIT_H

/**
 * @brief 初始化 DRV 层（含 HAL 外设初始化）
 *
 * 初始化顺序：HAL 外设 → DRV 设备
 * 1. GPIO 端口就绪检查
 * 2. SPI3 总线初始化
 * 3. LH001-91 控制引脚 + ECG AFE 初始化
 * 4. I2C1 总线初始化 + LIS2DH12 自检
 *
 * @return 0 成功
 * @return negative 错误码
 */
int drv_init(void);

#endif /* DRV_INIT_H */

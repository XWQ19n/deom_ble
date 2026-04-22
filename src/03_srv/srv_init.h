/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file srv_init.h
 * @brief SRV Layer Initialization - SRV 层初始化接口
 *
 * SRV 层链式初始化入口，APP 层通过此接口初始化 SRV + DRV。
 */

#ifndef SRV_INIT_H
#define SRV_INIT_H

/**
 * @brief 初始化 SRV 层（含 DRV 层初始化）
 *
 * 初始化顺序：DRV init → BLE 服务 → 采集服务 → 存储服务
 *
 * @return 0 成功
 * @return negative 错误码
 */
int srv_init(void);

/**
 * @brief 启动 BLE 广播
 *
 * @return 0 成功
 * @return negative 错误码
 */
int srv_ble_start_advertising(void);

#endif /* SRV_INIT_H */

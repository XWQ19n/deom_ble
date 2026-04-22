/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file app_init.h
 * @brief APP Layer Initialization - APP 层初始化接口
 *
 * APP 层链式初始化入口，ENT 层通过此接口初始化 APP + SRV。
 */

#ifndef APP_INIT_H
#define APP_INIT_H

/**
 * @brief 初始化 APP 层（含 SRV 层初始化）
 *
 * 初始化顺序：SRV init → APP 业务（BLE 状态机）
 *
 * @return 0 成功
 * @return negative 错误码
 */
int app_init(void);

/**
 * @brief 启动应用（BLE 广播等）
 *
 * @return 0 成功
 * @return negative 错误码
 */
int app_start(void);

#endif /* APP_INIT_H */

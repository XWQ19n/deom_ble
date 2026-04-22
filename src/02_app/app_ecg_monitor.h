/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file app_ecg_monitor.h
 * @brief ECG Monitor Application - ECG 监护应用状态机接口
 *
 * 纯业务逻辑层，零硬件依赖。
 * 管理 ECG 设备的状态机，响应 BLE 事件，控制采集和发送服务。
 */

#ifndef APP_ECG_MONITOR_H
#define APP_ECG_MONITOR_H

#include <stdint.h>

/**
 * @brief 初始化 ECG 监护状态机
 *
 * @return 0 成功
 */
int app_ecg_monitor_init(void);

/**
 * @brief 获取当前应用状态
 *
 * @return 当前状态 (APP_STATE_IDLE / CONNECTED / SAMPLING)
 */
uint8_t app_ecg_monitor_get_state(void);

#endif /* APP_ECG_MONITOR_H */

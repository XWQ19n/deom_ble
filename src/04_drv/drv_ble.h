/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_ble.h
 * @brief BLE Device Driver Interface - BLE 设备驱动接口
 *
 * DRV 层 BLE 封装，SRV 层通过此接口访问 BLE 功能。
 * 内部调用 HAL BLE 接口，屏蔽硬件细节。
 */

#ifndef DRV_BLE_H
#define DRV_BLE_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief BLE 事件回调函数集合
 *
 * 由 SRV 层注册，DRV 层在对应事件发生时调用。
 */
typedef struct {
    void (*on_connected)(void);
    void (*on_disconnected)(uint8_t reason);
    void (*on_mtu_updated)(uint16_t mtu);
    void (*on_ctrl_command)(uint8_t cmd, const uint8_t *data, uint16_t len);
    void (*on_data_notify_enabled)(bool enabled);
    void (*on_lead_notify_enabled)(bool enabled);
} drv_ble_cbs_t;

/**
 * @brief 初始化 BLE 设备驱动
 *
 * @param cbs 事件回调函数集
 * @return 0 成功, -1 失败
 */
int drv_ble_init(const drv_ble_cbs_t *cbs);

/**
 * @brief 启动 BLE 广播
 *
 * @return 0 成功, -1 失败
 */
int drv_ble_adv_start(void);

/**
 * @brief 检查 BLE 是否已连接
 */
bool drv_ble_is_connected(void);

/**
 * @brief 检查 ECG 数据通知是否已启用
 */
bool drv_ble_ecg_notify_enabled(void);

/**
 * @brief 发送 ECG 数据
 *
 * @return 0 成功, -1 失败
 */
int drv_ble_send_ecg(const uint8_t *data, uint16_t len);

/**
 * @brief 发送命令响应
 *
 * @return 0 成功, -1 失败
 */
int drv_ble_send_response(const uint8_t *data, uint16_t len);

/**
 * @brief 设置设备状态字节
 */
void drv_ble_set_device_status(uint8_t status);

#endif /* DRV_BLE_H */

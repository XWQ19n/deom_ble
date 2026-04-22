/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file svc_ecg_ble.h
 * @brief ECG BLE Transmission Service - ECG BLE 发送服务接口
 *
 * 管理 ECG 数据的 BLE 发送：
 * - 从采集服务获取数据包
 * - 通过 HAL BLE 接口发送 Notify
 * - 流控管理
 */

#ifndef SVC_ECG_BLE_H
#define SVC_ECG_BLE_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief BLE 事件回调函数集
 *
 * 镜像 hal_ble_cbs_t，应用层通过此类型注册回调，
 * 无需包含 hal/hal_ble.h。
 */
typedef struct {
    void (*on_connected)(void);
    void (*on_disconnected)(uint8_t reason);
    void (*on_mtu_updated)(uint16_t mtu);
    void (*on_ctrl_command)(uint8_t cmd, const uint8_t *data, uint16_t len);
    void (*on_data_notify_enabled)(bool enabled);
    void (*on_lead_notify_enabled)(bool enabled);
} svc_ble_cbs_t;

/**
 * @brief 初始化 BLE 协议栈 + 发送服务
 *
 * 内部完成：hal_ble_init(cbs) + 创建发送线程（初始挂起）。
 * 合并了原 app_ecg_monitor_init 中的 hal_ble_init 调用。
 *
 * @param cbs BLE 事件回调（不可为 NULL）
 * @return 0 成功
 */
int svc_ecg_ble_init(const svc_ble_cbs_t *cbs);

/**
 * @brief 启动 BLE 发送服务
 *
 * 唤醒发送线程，开始从 fifo 取数据并发送。
 *
 * @return 0 成功
 */
int svc_ecg_ble_start(void);

/**
 * @brief 停止 BLE 发送服务
 *
 * 挂起发送线程，清空缓冲。
 *
 * @return 0 成功
 */
int svc_ecg_ble_stop(void);

/**
 * @brief 启动 BLE 广播
 *
 * 封装 hal_ble_adv_start()，供应用层调用。
 * 应用层不应直接包含 hal_ble.h。
 *
 * @return 0 成功
 */
int svc_ecg_ble_start_advertising(void);

/**
 * @brief 检查 BLE 是否已连接
 *
 * @return true 已连接
 */
bool svc_ecg_ble_is_connected(void);

/**
 * @brief 设置设备状态字节
 *
 * @param status 设备状态 (0x00=空闲, 0x01=采样中)
 */
void svc_ecg_ble_set_device_status(uint8_t status);

/**
 * @brief 发送命令响应
 *
 * 用于回复文件列表、存储状态等命令。
 *
 * @param data 数据缓冲区
 * @param len 数据长度
 * @return 0 成功
 *         -1 失败
 */
int svc_ecg_ble_send_response(const uint8_t *data, uint16_t len);

#endif /* SVC_ECG_BLE_H */

/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file hal_ble.h
 * @brief BLE Abstract Interface - BLE 硬件抽象接口
 *
 * 定义 BLE 协议栈的统一操作接口，涵盖：
 * - 协议栈生命周期（初始化、广播）
 * - 连接管理（连接状态、MTU、断开）
 * - GATT 数据操作（ECG 数据发送、导联状态、设备状态）
 *
 * 平台切换时（如从 nRF52840 换到其他 BLE 芯片），
 * 只需替换 hal_ble_zephyr.c 实现，上层代码无需改动。
 */

#ifndef HAL_BLE_H
#define HAL_BLE_H

#include "00_common/common.h"

/* ============================================================================
 * BLE Types - BLE 相关类型
 * ============================================================================ */

/** @brief BLE 连接状态 */
typedef enum {
    HAL_BLE_STATE_IDLE,
    HAL_BLE_STATE_CONNECTED,
    HAL_BLE_STATE_DISCONNECTED,
} hal_ble_state_t;

/**
 * @brief BLE 事件回调函数集合
 *
 * 由应用层注册，驱动层在对应事件发生时调用。
 * 所有回调均可为 NULL。
 */
typedef struct {
    /** @brief BLE 连接成功 */
    void (*on_connected)(void);

    /** @brief BLE 连接断开 @param reason 断开原因码 */
    void (*on_disconnected)(uint8_t reason);

    /** @brief MTU 协商完成 @param mtu 协商后的 MTU 大小 */
    void (*on_mtu_updated)(uint16_t mtu);

    /** @brief 收到控制命令 @param cmd 命令码 @param data 参数 @param len 参数长度 */
    void (*on_ctrl_command)(uint8_t cmd, const uint8_t *data, uint16_t len);

    /** @brief ECG 数据通知开关变更 @param enabled true=已启用 */
    void (*on_data_notify_enabled)(bool enabled);

    /** @brief 导联状态通知开关变更 @param enabled true=已启用 */
    void (*on_lead_notify_enabled)(bool enabled);
} hal_ble_cbs_t;

/* ============================================================================
 * BLE Stack Lifecycle - BLE 协议栈生命周期
 * ============================================================================ */

/**
 * @brief 初始化 BLE 协议栈
 *
 * 完成协议栈使能、GATT 服务注册、回调注册。
 * 必须在使用其他 BLE 函数前调用。
 *
 * @param cbs 事件回调函数集（不可为 NULL）
 *
 * @return HAL_OK 成功
 * @return HAL_INVALID 参数为 NULL
 * @return HAL_ERROR 协议栈初始化失败
 */
hal_status_t hal_ble_init(const hal_ble_cbs_t *cbs);

/**
 * @brief 启动 BLE 广播
 *
 * @return HAL_OK 成功
 * @return HAL_ERROR 广播启动失败
 */
hal_status_t hal_ble_adv_start(void);

/**
 * @brief 停止 BLE 广播
 *
 * @return HAL_OK 成功
 * @return HAL_ERROR 停止失败
 */
hal_status_t hal_ble_adv_stop(void);

/* ============================================================================
 * Connection Management - 连接管理
 * ============================================================================ */

/**
 * @brief 检查 BLE 是否已连接
 *
 * @return true 已连接
 * @return false 未连接
 */
bool hal_ble_is_connected(void);

/**
 * @brief 获取当前协商的 MTU 大小
 *
 * @return MTU 大小（字节），未连接返回 0
 */
uint16_t hal_ble_get_mtu(void);

/**
 * @brief 主动断开 BLE 连接
 *
 * @return HAL_OK 成功
 * @return HAL_ERROR 未连接或断开失败
 */
hal_status_t hal_ble_disconnect(void);

/* ============================================================================
 * GATT Data Operations - GATT 数据操作
 * ============================================================================ */

/**
 * @brief 发送 ECG 数据通知
 *
 * 通过 GATT Notify 向 Central 发送心电数据。
 *
 * @param data 数据缓冲区
 * @param len  数据长度（不应超过 MTU-3）
 *
 * @return HAL_OK     发送成功
 * @return HAL_ERROR  未连接 / 通知未启用 / 超过 MTU / 发送失败
 *
 * @warning 不可在 ISR 中调用，应在工作队列或线程中调用
 */
hal_status_t hal_ble_send_ecg_data(const uint8_t *data, uint16_t len);

/**
 * @brief 发送导联脱落状态通知
 *
 * @param status 导联状态字节
 *               - bit0: LO+ 脱落 (1=脱落)
 *               - bit1: LO- 脱落 (1=脱落)
 *
 * @return HAL_OK 发送成功
 * @return HAL_ERROR 未连接 / 通知未启用
 */
hal_status_t hal_ble_send_lead_status(uint8_t status);

/**
 * @brief 设置设备状态（可被 Central 读取）
 *
 * @param status 设备状态字节
 *               - bit0: 采样中
 *               - bit1-7: 保留
 */
void hal_ble_set_device_status(uint8_t status);

/**
 * @brief 获取设备状态
 *
 * @return 当前设备状态字节
 */
uint8_t hal_ble_get_device_status(void);

/**
 * @brief 检查 ECG 数据通知是否被 Central 订阅
 *
 * @return true 已订阅
 * @return false 未订阅
 */
bool hal_ble_ecg_notify_enabled(void);

/**
 * @brief 检查导联状态通知是否被 Central 订阅
 *
 * @return true 已订阅
 * @return false 未订阅
 */
bool hal_ble_lead_notify_enabled(void);

/* ============================================================================
 * Command Response - 命令响应
 * ============================================================================ */

/**
 * @brief 发送命令响应数据
 *
 * 用于回复控制命令，如文件列表、存储状态等。
 *
 * @param data 数据缓冲区
 * @param len  数据长度
 *
 * @return HAL_OK     发送成功
 * @return HAL_ERROR  未连接 / 发送失败
 */
hal_status_t hal_ble_send_response(const uint8_t *data, uint16_t len);

#endif /* HAL_BLE_H */

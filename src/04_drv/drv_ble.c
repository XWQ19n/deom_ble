/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_ble.c
 * @brief BLE Device Driver - BLE 设备驱动实现
 *
 * 封装 HAL BLE 接口，供 SRV 层调用。
 * SRV 层不直接 include hal_ble.h。
 */

#include <zephyr/logging/log.h>

#include "04_drv/drv_ble.h"
#include "05_hal/hal_ble.h"

LOG_MODULE_REGISTER(drv_ble, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * DRV BLE Implementation - DRV BLE 实现
 * ============================================================================ */

int drv_ble_init(const drv_ble_cbs_t *cbs)
{
    if (!cbs) {
        return -1;
    }

    /* 将 drv_ble_cbs_t 映射为 hal_ble_cbs_t */
    static hal_ble_cbs_t hal_cbs;

    hal_cbs.on_connected           = cbs->on_connected;
    hal_cbs.on_disconnected        = cbs->on_disconnected;
    hal_cbs.on_mtu_updated         = cbs->on_mtu_updated;
    hal_cbs.on_ctrl_command        = cbs->on_ctrl_command;
    hal_cbs.on_data_notify_enabled = cbs->on_data_notify_enabled;
    hal_cbs.on_lead_notify_enabled = cbs->on_lead_notify_enabled;

    hal_status_t ret = hal_ble_init(&hal_cbs);
    return (ret == HAL_OK) ? 0 : -1;
}

int drv_ble_adv_start(void)
{
    hal_status_t ret = hal_ble_adv_start();
    return (ret == HAL_OK) ? 0 : -1;
}

bool drv_ble_is_connected(void)
{
    return hal_ble_is_connected();
}

bool drv_ble_ecg_notify_enabled(void)
{
    return hal_ble_ecg_notify_enabled();
}

int drv_ble_send_ecg(const uint8_t *data, uint16_t len)
{
    hal_status_t ret = hal_ble_send_ecg_data(data, len);
    return (ret == HAL_OK) ? 0 : -1;
}

int drv_ble_send_response(const uint8_t *data, uint16_t len)
{
    hal_status_t ret = hal_ble_send_response(data, len);
    return (ret == HAL_OK) ? 0 : -1;
}

void drv_ble_set_device_status(uint8_t status)
{
    hal_ble_set_device_status(status);
}

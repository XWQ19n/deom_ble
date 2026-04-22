/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_ble_zephyr.c
 * @brief BLE Driver Implementation for nRF52840 (Zephyr)
 *
 * 基于 Zephyr BLE 协议栈实现 hal_ble.h 接口。
 * 封装所有 Zephyr BLE API 调用，使上层服务层无需包含
 * zephyr/bluetooth headers.
 *
 * 本文件合并了原 ble_service.c 和 ecg_gatt.c 的核心逻辑：
 * - BLE 协议栈初始化 (bt_enable)
 * - 连接回调管理 (BT_CONN_CB_DEFINE)
 * - GATT 服务定义 (BT_GATT_SERVICE_DEFINE)
 * - 广播数据 (Advertising Data)
 * - MTU 协商 (att_mtu_updated)
 * - 连接参数更新 (bt_conn_le_param_update)
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>

#ifdef CONFIG_MCUMGR_TRANSPORT_BT
#include <zephyr/mgmt/mcumgr/transport/smp_bt.h>
#endif

#include "05_hal/hal_ble.h"
#include "00_common/app_config.h"

LOG_MODULE_REGISTER(hal_ble, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Static Variables - 静态变量
 * ============================================================================ */

/** @brief 当前 BLE 连接句柄 */
static struct bt_conn *current_conn;

/** @brief 用户注册的回调函数集 */
static const hal_ble_cbs_t *app_cbs;

/** @brief 连接参数更新延时 work（iOS 兼容：连接后延迟发起） */
static struct k_work_delayable param_update_work;

/** @brief 断连后自动重启广播 work */
static struct k_work adv_restart_work;

static void param_update_work_handler(struct k_work *work)
{
    if (!current_conn) {
        return;
    }

    int err = bt_conn_le_param_update(current_conn,
        BT_LE_CONN_PARAM(APP_CONN_INTERVAL_MIN, APP_CONN_INTERVAL_MAX,
                         APP_CONN_SLAVE_LATENCY, APP_CONN_TIMEOUT));
    if (err) {
        LOG_WRN("Conn param update request failed (%d)", err);
    }
}

static void adv_restart_work_handler(struct k_work *work)
{
    hal_status_t ret = hal_ble_adv_start();
    if (ret != HAL_OK) {
        LOG_ERR("Auto-restart advertising failed");
        return;
    }
    LOG_INF("Advertising restarted after disconnect");
}

/** @brief 设备状态字节 */
static uint8_t ecg_device_status;

/** @brief 导联状态字节 */
static uint8_t ecg_lead_status;

/** @brief ECG 数据通知是否启用 */
static bool ecg_data_notify_enabled;

/** @brief 导联状态通知是否启用 */
static bool ecg_lead_status_notify_enabled;

/* ============================================================================
 * UUID Definitions - UUID 定义
 * ============================================================================ */

static struct bt_uuid_128 ecg_service_uuid = BT_UUID_INIT_128(ECG_SERVICE_UUID);
static struct bt_uuid_128 ecg_data_char_uuid = BT_UUID_INIT_128(ECG_DATA_CHAR_UUID);
static struct bt_uuid_128 ecg_ctrl_char_uuid = BT_UUID_INIT_128(ECG_CTRL_CHAR_UUID);
static struct bt_uuid_128 ecg_lead_status_char_uuid = BT_UUID_INIT_128(ECG_LEAD_STATUS_CHAR_UUID);
static struct bt_uuid_128 ecg_device_info_char_uuid = BT_UUID_INIT_128(ECG_DEVICE_INFO_CHAR_UUID);

/* ============================================================================
 * Advertising Data - 广播数据
 * ============================================================================ */

/** @brief 广播参数（使用 app_config.h 自定义间隔，传入 scan response 自动可连接） */
static struct bt_le_adv_param adv_param = BT_LE_ADV_PARAM_INIT(
    BT_LE_ADV_OPT_CONN | BT_LE_ADV_OPT_USE_IDENTITY,
    APP_ADV_INTERVAL_MIN, APP_ADV_INTERVAL_MAX, NULL);

/* ad[] = Flags + SMP UUID (for OTA tool device discovery)
 * Total: 3 (flags) + 18 (SMP UUID128) = 21 bytes, fits in 31.
 * sd[] = Name + ECG Service UUID
 * Total: 13 (name) + 18 (ECG UUID128) = 31 bytes, exact fit.
 */
static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
#ifdef CONFIG_MCUMGR_TRANSPORT_BT
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, SMP_BT_SVC_UUID_VAL),
#endif
};

static const struct bt_data sd[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, APP_BLE_DEVICE_NAME, sizeof(APP_BLE_DEVICE_NAME) - 1),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, ECG_SERVICE_UUID),
};

/* ============================================================================
 * GATT CCC Callbacks - GATT CCC 配置变更回调
 * ============================================================================ */

static void ecg_data_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    ARG_UNUSED(attr);

    ecg_data_notify_enabled = (value == BT_GATT_CCC_NOTIFY);

    LOG_INF("ECG Data notifications %s", ecg_data_notify_enabled ? "enabled" : "disabled");

    if (app_cbs && app_cbs->on_data_notify_enabled) {
        app_cbs->on_data_notify_enabled(ecg_data_notify_enabled);
    }
}

static void ecg_lead_status_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    ARG_UNUSED(attr);

    ecg_lead_status_notify_enabled = (value == BT_GATT_CCC_NOTIFY);

    LOG_INF("Lead Status notifications %s", ecg_lead_status_notify_enabled ? "enabled" : "disabled");

    if (app_cbs && app_cbs->on_lead_notify_enabled) {
        app_cbs->on_lead_notify_enabled(ecg_lead_status_notify_enabled);
    }
}

/* ============================================================================
 * GATT Read/Write Callbacks - GATT 读写回调
 * ============================================================================ */

static ssize_t read_lead_status(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                void *buf, uint16_t len, uint16_t offset)
{
    return bt_gatt_attr_read(conn, attr, buf, len, offset,
                             &ecg_lead_status, sizeof(ecg_lead_status));
}

static ssize_t read_device_status(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                  void *buf, uint16_t len, uint16_t offset)
{
    return bt_gatt_attr_read(conn, attr, buf, len, offset,
                             &ecg_device_status, sizeof(ecg_device_status));
}

static ssize_t write_ctrl(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
    const uint8_t *data = buf;

    if (offset > 0) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    }

    if (flags & BT_GATT_WRITE_FLAG_PREPARE) {
        return BT_GATT_ERR(BT_ATT_ERR_WRITE_NOT_PERMITTED);
    }

    if (len == 0) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }

    LOG_HEXDUMP_INF(data, len, "Control command received");

    if (app_cbs && app_cbs->on_ctrl_command) {
        app_cbs->on_ctrl_command(data[0], (len > 1) ? &data[1] : NULL, len - 1);
    }

    return len;
}

/* ============================================================================
 * GATT Service Definition - GATT 服务定义
 * ============================================================================ */

BT_GATT_SERVICE_DEFINE(ecg_gatt_service,

    /* ECG 主服务 */
    BT_GATT_PRIMARY_SERVICE((struct bt_uuid *)&ecg_service_uuid),

    /* ECG 数据特征值 (Notify) */
    BT_GATT_CHARACTERISTIC((struct bt_uuid *)&ecg_data_char_uuid,
                           BT_GATT_CHRC_NOTIFY,
                           BT_GATT_PERM_NONE,
                           NULL, NULL, NULL),
    BT_GATT_CCC(ecg_data_ccc_cfg_changed,
                BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

    /* ECG 控制特征值 (Write without response) */
    BT_GATT_CHARACTERISTIC((struct bt_uuid *)&ecg_ctrl_char_uuid,
                           BT_GATT_CHRC_WRITE_WITHOUT_RESP,
                           BT_GATT_PERM_WRITE,
                           NULL, write_ctrl, NULL),

    /* 导联状态特征值 (Read + Notify) */
    BT_GATT_CHARACTERISTIC((struct bt_uuid *)&ecg_lead_status_char_uuid,
                           BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
                           BT_GATT_PERM_READ,
                           read_lead_status, NULL, NULL),
    BT_GATT_CCC(ecg_lead_status_ccc_cfg_changed,
                BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

    /* 设备状态特征值 (Read) */
    BT_GATT_CHARACTERISTIC((struct bt_uuid *)&ecg_device_info_char_uuid,
                           BT_GATT_CHRC_READ,
                           BT_GATT_PERM_READ,
                           read_device_status, NULL, NULL),
);

/*
 * GATT Attribute Index — 避免硬编码 magic number
 *
 * [0] PRIMARY_SERVICE
 * [1] ECG Data   - char decl
 * [2] ECG Data   - char value  ← notify 目标
 * [3] ECG Data   - CCC
 * [4] ECG Ctrl   - char decl
 * [5] ECG Ctrl   - char value
 * [6] Lead Status - char decl
 * [7] Lead Status - char value  ← notify 目标
 * [8] Lead Status - CCC
 * [9] Device Info - char decl
 * [10] Device Info - char value
 */
#define ECG_DATA_ATTR_IDX        2
#define LEAD_STATUS_ATTR_IDX     7

/* ============================================================================
 * BLE Connection Callbacks - BLE 连接回调
 * ============================================================================ */

static void connected(struct bt_conn *conn, uint8_t err)
{
    if (err) {
        LOG_ERR("Connection failed (err 0x%02x)", err);
        return;
    }

    LOG_INF("Connected");

    current_conn = bt_conn_ref(conn);

    /* 延迟发起连接参数更新，兼容 iOS 设备（至少 500ms） */
    k_work_reschedule(&param_update_work, K_MSEC(500));

    if (app_cbs && app_cbs->on_connected) {
        app_cbs->on_connected();
    }
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    LOG_INF("Disconnected (reason 0x%02x)", reason);

    struct bt_conn *tmp = current_conn;
    current_conn = NULL;

    if (tmp) {
        bt_conn_unref(tmp);
    }

    if (app_cbs && app_cbs->on_disconnected) {
        app_cbs->on_disconnected(reason);
    }

    /* 断连后自动重启广播 */
    k_work_submit(&adv_restart_work);
}

static void recycled(void)
{
    LOG_INF("Connection object recycled");
}

static void le_param_updated(struct bt_conn *conn, uint16_t interval,
                             uint16_t latency, uint16_t timeout)
{
    LOG_INF("Conn params: interval=%u, latency=%u, timeout=%u",
            interval, latency, timeout);
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
    .connected = connected,
    .disconnected = disconnected,
    .recycled = recycled,
    .le_param_updated = le_param_updated,
};

/* ============================================================================
 * GATT MTU Callback - GATT MTU 更新回调
 * ============================================================================ */

static void att_mtu_updated(struct bt_conn *conn, uint16_t tx, uint16_t rx)
{
    LOG_INF("MTU updated: TX=%u, RX=%u", tx, rx);

    if (app_cbs && app_cbs->on_mtu_updated) {
        app_cbs->on_mtu_updated(tx);
    }
}

static struct bt_gatt_cb gatt_callbacks = {
    .att_mtu_updated = att_mtu_updated,
};

/* ============================================================================
 * HAL Interface Implementation - HAL 接口实现
 * ============================================================================ */

hal_status_t hal_ble_init(const hal_ble_cbs_t *cbs)
{
    int err;

    if (!cbs) {
        return HAL_INVALID;
    }

    app_cbs = cbs;

    /* 初始化状态变量 */
    ecg_device_status = 0;
    ecg_lead_status = 0;
    ecg_data_notify_enabled = false;
    ecg_lead_status_notify_enabled = false;

    /* 初始化 BLE 协议栈 */
    err = bt_enable(NULL);
    if (err) {
        LOG_ERR("Bluetooth init failed (err %d)", err);
        return HAL_ERROR;
    }

    LOG_INF("Bluetooth initialized");

    /* 注册 GATT MTU 回调 */
    bt_gatt_cb_register(&gatt_callbacks);

    /* 初始化连接参数更新延时 work */
    k_work_init_delayable(&param_update_work, param_update_work_handler);

    /* 初始化断连后自动重启广播 work */
    k_work_init(&adv_restart_work, adv_restart_work_handler);

    return HAL_OK;
}

hal_status_t hal_ble_adv_start(void)
{
    int err;

    err = bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
    if (err) {
        LOG_ERR("Advertising failed to start (err %d)", err);
        return HAL_ERROR;
    }

    LOG_INF("Advertising started");
    return HAL_OK;
}

hal_status_t hal_ble_adv_stop(void)
{
    int err;

    err = bt_le_adv_stop();
    if (err) {
        LOG_ERR("Advertising failed to stop (err %d)", err);
        return HAL_ERROR;
    }

    LOG_INF("Advertising stopped");
    return HAL_OK;
}

bool hal_ble_is_connected(void)
{
    return current_conn != NULL;
}

uint16_t hal_ble_get_mtu(void)
{
    struct bt_conn *conn = current_conn;
    if (!conn) {
        return 0;
    }
    return bt_gatt_get_mtu(conn);
}

hal_status_t hal_ble_disconnect(void)
{
    struct bt_conn *conn = current_conn;
    if (!conn) {
        return HAL_ERROR;
    }

    int err = bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
    return err ? HAL_ERROR : HAL_OK;
}

hal_status_t hal_ble_send_ecg_data(const uint8_t *data, uint16_t len)
{
    struct bt_conn *conn = current_conn;
    if (!conn) {
        return HAL_ERROR;
    }

    if (!ecg_data_notify_enabled) {
        return HAL_ERROR;
    }

    /* MTU 裕量检查 */
    uint16_t mtu = bt_gatt_get_mtu(conn);
    if (len > (mtu - 3)) {
        LOG_ERR("Packet %uB exceeds MTU-%u=%uB", len, 3, mtu - 3);
        return HAL_ERROR;
    }

    /* 本地 ref 防止发送期间连接被释放 */
    bt_conn_ref(conn);
    int err = bt_gatt_notify(conn, &ecg_gatt_service.attrs[ECG_DATA_ATTR_IDX], data, len);
    bt_conn_unref(conn);

    return err ? HAL_ERROR : HAL_OK;
}

hal_status_t hal_ble_send_lead_status(uint8_t status)
{
    struct bt_conn *conn = current_conn;
    if (!conn) {
        return HAL_ERROR;
    }

    if (!ecg_lead_status_notify_enabled) {
        return HAL_ERROR;
    }

    ecg_lead_status = status;

    bt_conn_ref(conn);
    int err = bt_gatt_notify(conn, &ecg_gatt_service.attrs[LEAD_STATUS_ATTR_IDX],
                             &status, sizeof(status));
    bt_conn_unref(conn);

    return err ? HAL_ERROR : HAL_OK;
}

void hal_ble_set_device_status(uint8_t status)
{
    ecg_device_status = status;
}

uint8_t hal_ble_get_device_status(void)
{
    return ecg_device_status;
}

bool hal_ble_ecg_notify_enabled(void)
{
    return ecg_data_notify_enabled;
}

bool hal_ble_lead_notify_enabled(void)
{
    return ecg_lead_status_notify_enabled;
}

hal_status_t hal_ble_send_response(const uint8_t *data, uint16_t len)
{
    struct bt_conn *conn = current_conn;
    if (!conn) {
        return HAL_ERROR;
    }

    if (!ecg_data_notify_enabled) {
        return HAL_ERROR;
    }

    /* MTU 裕量检查 */
    uint16_t mtu = bt_gatt_get_mtu(conn);
    if (len > (mtu - 3)) {
        LOG_ERR("Response %uB exceeds MTU-%u=%uB", len, 3, mtu - 3);
        return HAL_ERROR;
    }

    /* 复用 ECG Data 特征值发送响应 */
    bt_conn_ref(conn);
    int err = bt_gatt_notify(conn, &ecg_gatt_service.attrs[ECG_DATA_ATTR_IDX], data, len);
    bt_conn_unref(conn);

    return err ? HAL_ERROR : HAL_OK;
}

/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file app_config.h
 * @brief 应用全局配置
 *
 * 集中定义 BLE 参数、GATT UUID、控制命令、数据包格式和应用状态。
 * 这里保留“是什么”和“当前为什么这么配”，长说明建议放到 docs。
 */

#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* ============================================================================
 * BLE config
 * ========================================================================== */

/** @brief BLE 设备名 */
#define APP_BLE_DEVICE_NAME         "ECG_Monitor"

/** @brief 广播间隔下限，单位 0.625 ms */
#define APP_ADV_INTERVAL_MIN        160     /* 100 ms */

/** @brief 广播间隔上限，单位 0.625 ms */
#define APP_ADV_INTERVAL_MAX        320     /* 200 ms */

/** @brief 连接间隔下限，单位 1.25 ms */
#define APP_CONN_INTERVAL_MIN       12      /* 15 ms */

/** @brief 连接间隔上限，单位 1.25 ms */
#define APP_CONN_INTERVAL_MAX       24      /* 30 ms */

/** @brief Slave latency，实时流场景固定为 0 */
#define APP_CONN_SLAVE_LATENCY      0       /* No skip */

/** @brief 连接监督超时，单位 10 ms */
#define APP_CONN_TIMEOUT            400     /* 4 seconds */

/* ============================================================================
 * GATT UUIDs
 * ========================================================================== */

/** @brief ECG 主服务 UUID */
#define ECG_SERVICE_UUID            0xEE, 0xEE, 0x01, 0x00, \
                                    0x00, 0x00, 0x10, 0x00, \
                                    0x80, 0x00, 0x00, 0x80, \
                                    0x5F, 0x9B, 0x34, 0xFB

/** @brief ECG 数据特征 UUID，用于 Notify 数据包 */
#define ECG_DATA_CHAR_UUID          0xEE, 0xEE, 0x02, 0x00, \
                                    0x00, 0x00, 0x10, 0x00, \
                                    0x80, 0x00, 0x00, 0x80, \
                                    0x5F, 0x9B, 0x34, 0xFB

/** @brief ECG 控制特征 UUID，用于写入命令 */
#define ECG_CTRL_CHAR_UUID          0xEE, 0xEE, 0x03, 0x00, \
                                    0x00, 0x00, 0x10, 0x00, \
                                    0x80, 0x00, 0x00, 0x80, \
                                    0x5F, 0x9B, 0x34, 0xFB

/** @brief 导联状态特征 UUID */
#define ECG_LEAD_STATUS_CHAR_UUID   0xEE, 0xEE, 0x04, 0x00, \
                                    0x00, 0x00, 0x10, 0x00, \
                                    0x80, 0x00, 0x00, 0x80, \
                                    0x5F, 0x9B, 0x34, 0xFB

/** @brief 设备信息特征 UUID */
#define ECG_DEVICE_INFO_CHAR_UUID   0xEE, 0xEE, 0x05, 0x00, \
                                    0x00, 0x00, 0x10, 0x00, \
                                    0x80, 0x00, 0x00, 0x80, \
                                    0x5F, 0x9B, 0x34, 0xFB

/* ============================================================================
 * ECG control commands
 * ========================================================================== */

/** @brief 开始采样 */
#define ECG_CMD_START               0x01

/** @brief 停止采样 */
#define ECG_CMD_STOP                0x02

/** @brief 设置采样率，参数见 `ECG_SAMPLE_RATE_*` */
#define ECG_CMD_SET_SAMPLE_RATE     0x03

/** @brief 查询设备状态 */
#define ECG_CMD_GET_STATUS          0x04

/** @brief 复位 LH001-91 */
#define ECG_CMD_RESET_LH00191       0x05

/** @brief 启动模拟采样 */
#define ECG_CMD_START_SIM           0x06

/* ============================================================================
 * Storage commands
 * ========================================================================== */

/** @brief 开始录制到存储介质 */
#define ECG_CMD_RECORD_START        0x10

/** @brief 停止录制 */
#define ECG_CMD_RECORD_STOP         0x11

/** @brief 设置设备时间 */
#define ECG_CMD_SET_TIME            0x12

/** @brief 获取录制文件列表 */
#define ECG_CMD_LIST_FILES          0x13

/** @brief 删除录制文件 */
#define ECG_CMD_DELETE_FILE         0x14

/** @brief 查询存储状态 */
#define ECG_CMD_STORAGE_STATUS      0x15

/** @brief 250 Hz */
#define ECG_SAMPLE_RATE_250HZ       0x00

/** @brief 500 Hz */
#define ECG_SAMPLE_RATE_500HZ       0x01

/* ============================================================================
 * Packet format
 * ========================================================================== */

/** @brief 单个样点大小，24-bit 有符号值 */
#define ECG_SAMPLE_SIZE             3       /* 3 bytes */

/** @brief 序号字段大小，16-bit */
#define ECG_SEQ_SIZE                2       /* 2 bytes */

/**
 * @brief 每包样点数
 *
 * 当前协议固定为每包 20 个样点。
 * 250 Hz 下约 80 ms 一包，500 Hz 下约 40 ms 一包。
 */
#define ECG_SAMPLES_PER_PACKET      20

/**
 * @brief ECG 数据包总大小
 *
 * 公式：`2B seq + 20 * 3B sample = 62B`
 */
#define ECG_PACKET_SIZE             (ECG_SEQ_SIZE + (ECG_SAMPLES_PER_PACKET * ECG_SAMPLE_SIZE))

/* ============================================================================
 * Device info
 * ========================================================================== */

/** @brief 固件版本 */
#define APP_FW_VERSION              "1.0.0"

/** @brief 硬件版本 */
#define APP_HW_VERSION              "1.0"

/** @brief 厂商名 */
#define APP_MANUFACTURER            "DEOM"

/** @brief 设备型号 */
#define APP_MODEL_NUMBER            "ECG-BLE-001"

/* ============================================================================
 * Lead status bits
 * ========================================================================== */

/** @brief LO+ 脱落位 */
#define ECG_LEAD_LO_PLUS            (1 << 0)

/** @brief LO- 脱落位 */
#define ECG_LEAD_LO_MINUS           (1 << 1)

/* ============================================================================
 * App state
 * ========================================================================== */

/**
 * @enum app_state
 * @brief 应用状态机
 */
enum app_state {
    /** @brief 广播中，等待连接 */
    APP_STATE_IDLE,

    /** @brief 已连接，等待命令 */
    APP_STATE_CONNECTED,

    /** @brief 采样并通过 BLE 发送 */
    APP_STATE_SAMPLING,

    /** @brief 采样并写入存储 */
    APP_STATE_RECORDING,
};

#endif /* APP_CONFIG_H */

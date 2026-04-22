/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file svc_ecg_acq.h
 * @brief ECG 采集服务接口
 *
 * 负责 ECG 样点采集、打包，并通过 k_fifo 交给 BLE 发送线程。
 */

#ifndef SVC_ECG_ACQ_H
#define SVC_ECG_ACQ_H

#include <zephyr/kernel.h>
#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * Data types
 * ========================================================================== */

/**
 * @brief 单个 ECG 数据包
 *
 * 格式固定为 `2B seq + 20 * 3B sample = 62B`。
 */
typedef struct {
    void    *fifo_reserved;    /* k_fifo 要求的首字段 */
    uint8_t  data[64];         /* 数据缓冲，按 64B 对齐 */
    uint8_t  data_len;         /* 实际有效长度 */
    uint8_t  _pad[3];          /* 补齐到 4B 对齐 */
} ecg_pkt_t;

/**
 * @brief ECG over BLE 链路统计
 */
typedef struct {
    uint32_t pkt_generated;
    uint32_t pkt_fifo_put;
    uint32_t pkt_fifo_drop;
    uint32_t pkt_notify_ok;
    uint32_t pkt_notify_fail;
    uint32_t pool_exhaust_count;
    uint32_t fifo_high_watermark;
} svc_ecg_link_stats_t;

/* ============================================================================
 * Service API
 * ========================================================================== */

/**
 * @brief 初始化 ECG 采集服务
 *
 * 创建采集线程、初始化同步对象和包池，并注册 DRDY ISR。
 *
 * @return 0 成功
 * @return negative 失败
 */
int svc_ecg_acq_init(void);

/**
 * @brief 启动 ECG 采集
 *
 * 根据当前模式启动真实采样或模拟采样，并唤醒采集线程。
 *
 * @return 0 成功
 * @return negative 失败
 */
int svc_ecg_acq_start(void);

/**
 * @brief 停止 ECG 采集
 *
 * 停止数据源并等待采集线程挂起，再清理残留 FIFO 数据。
 *
 * @return 0 成功
 * @return negative 失败
 */
int svc_ecg_acq_stop(void);

/**
 * @brief 获取采集输出 FIFO
 *
 * BLE 发送服务从这个 FIFO 取包。
 *
 * @return FIFO 指针
 */
struct k_fifo *svc_ecg_acq_get_fifo(void);

/**
 * @brief 归还一个数据包到包池
 *
 * @param pkt 待释放的数据包
 */
void svc_ecg_acq_free_pkt(ecg_pkt_t *pkt);

/**
 * @brief 设置采样率
 *
 * @param rate `0x00=250Hz`, `0x01=500Hz`
 */
void svc_ecg_acq_set_sample_rate(uint8_t rate);

/**
 * @brief 开关模拟采样模式
 *
 * 模拟模式下不读取真实 AFE，而是由定时器生成假数据。
 * 需要在 `svc_ecg_acq_start()` 之前设置。
 *
 * @param enable `true` 开启模拟，`false` 使用真实硬件
 */
void svc_ecg_acq_set_simulation(bool enable);

void svc_ecg_link_stats_reset(void);
void svc_ecg_link_stats_get(svc_ecg_link_stats_t *out_stats);
void svc_ecg_link_stats_note_pkt_generated(void);
void svc_ecg_link_stats_note_fifo_put(void);
void svc_ecg_link_stats_note_fifo_drop(void);
void svc_ecg_link_stats_note_fifo_take(void);
void svc_ecg_link_stats_note_notify_result(bool ok);
void svc_ecg_link_stats_note_pool_exhaust(void);
void svc_ecg_link_stats_log_now(void);

#endif /* SVC_ECG_ACQ_H */

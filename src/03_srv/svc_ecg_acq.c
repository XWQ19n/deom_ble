/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file svc_ecg_acq.c
 * @brief ECG 采集服务实现
 *
 * 数据路径：
 * DRDY ISR -> k_sem -> 采集线程 -> 读样点 -> 打包 -> k_fifo
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <string.h>

#include "03_srv/svc_ecg_acq.h"
#include "03_srv/svc_storage.h"
#include "04_drv/drv_gpio.h"
#include "04_drv/drv_lh00191.h"
#include "00_common/app_config.h"
#include "00_common/common_codec.h"

LOG_MODULE_REGISTER(svc_ecg_acq, CONFIG_LOG_DEFAULT_LEVEL);

/* ============================================================================
 * Thread config
 * ========================================================================== */

#define ECG_ACQ_THREAD_PRIORITY  -5    /* 采集线程优先级高于 BLE TX */
#define ECG_ACQ_THREAD_STACKSIZE 1536
#define ECG_LINK_STATS_LOG_PERIOD_MS 2000
#define ECG_POOL_EXHAUST_LOG_PERIOD_MS 1000

static K_THREAD_STACK_DEFINE(acq_thread_stack, ECG_ACQ_THREAD_STACKSIZE);
static struct k_thread acq_thread_data;
static k_tid_t acq_tid;

/* ============================================================================
 * Sync objects
 * ========================================================================== */

/** @brief DRDY 到来后唤醒采集线程 */
static struct k_sem acq_sem;

/** @brief stop 信号，用于让采集线程安全退出 k_poll */
static struct k_poll_signal stop_signal;

/** @brief 采集线程挂起前给 stop 调用方的确认 */
static struct k_sem stop_ack_sem;

/** @brief k_poll 事件：0=acq_sem，1=stop_signal */
static struct k_poll_event poll_events[2];

/** @brief 打包后的 ECG 数据输出到这个 FIFO */
static struct k_fifo acq_fifo;

/** @brief 采集线程运行标志 */
static volatile bool acq_running;

/** @brief 模拟模式开关：true=假数据，false=真实硬件 */
static volatile bool simulation_mode;

/** @brief 池耗尽告警的限频时间点 */
static int64_t next_pool_exhaust_log_ms;

typedef struct {
    svc_ecg_link_stats_t pub;
    uint32_t fifo_depth;
    int64_t next_log_ms;
} svc_ecg_link_stats_state_t;

static svc_ecg_link_stats_state_t link_stats;

/* ============================================================================
 * Packet pool
 * ========================================================================== */

#define PKT_POOL_COUNT  16

/** @brief 预分配数据包 */
static ecg_pkt_t pkt_pool[PKT_POOL_COUNT];

/** @brief 包池占用标记：0=空闲，1=已分配 */
static uint8_t pkt_used[PKT_POOL_COUNT];

static void link_stats_snapshot_locked(svc_ecg_link_stats_t *out_stats, uint32_t *fifo_depth)
{
    if (out_stats) {
        *out_stats = link_stats.pub;
    }
    if (fifo_depth) {
        *fifo_depth = link_stats.fifo_depth;
    }
}

static void link_stats_log_if_due(bool force)
{
    svc_ecg_link_stats_t snapshot;
    uint32_t fifo_depth;
    int64_t now = k_uptime_get();
    unsigned int key = irq_lock();

    if (!force && now < link_stats.next_log_ms) {
        irq_unlock(key);
        return;
    }

    link_stats_snapshot_locked(&snapshot, &fifo_depth);
    link_stats.next_log_ms = now + ECG_LINK_STATS_LOG_PERIOD_MS;
    irq_unlock(key);

    LOG_INF("ECG link stats: gen=%u fifo_put=%u fifo_drop=%u notify_ok=%u notify_fail=%u pool_exhaust=%u fifo_hwm=%u fifo_cur=%u",
            snapshot.pkt_generated,
            snapshot.pkt_fifo_put,
            snapshot.pkt_fifo_drop,
            snapshot.pkt_notify_ok,
            snapshot.pkt_notify_fail,
            snapshot.pool_exhaust_count,
            snapshot.fifo_high_watermark,
            fifo_depth);
}

static ecg_pkt_t *pkt_alloc(void)
{
    ecg_pkt_t *pkt = NULL;
    int key = irq_lock();

    for (int i = 0; i < PKT_POOL_COUNT; i++) {
        if (!pkt_used[i]) {
            pkt_used[i] = 1;
            pkt = &pkt_pool[i];
            break;
        }
    }

    irq_unlock(key);
    return pkt;
}

static void pkt_free(ecg_pkt_t *pkt)
{
    if (!pkt) {
        return;
    }

    int idx = pkt - pkt_pool;
    if (idx >= 0 && idx < PKT_POOL_COUNT) {
        int key = irq_lock();
        pkt_used[idx] = 0;
        irq_unlock(key);
    }
}

void svc_ecg_link_stats_reset(void)
{
    unsigned int key = irq_lock();

    memset(&link_stats, 0, sizeof(link_stats));
    link_stats.next_log_ms = k_uptime_get() + ECG_LINK_STATS_LOG_PERIOD_MS;
    next_pool_exhaust_log_ms = 0;

    irq_unlock(key);
}

void svc_ecg_link_stats_get(svc_ecg_link_stats_t *out_stats)
{
    if (!out_stats) {
        return;
    }

    unsigned int key = irq_lock();
    link_stats_snapshot_locked(out_stats, NULL);
    irq_unlock(key);
}

void svc_ecg_link_stats_note_pkt_generated(void)
{
    unsigned int key = irq_lock();
    link_stats.pub.pkt_generated++;
    irq_unlock(key);
}

void svc_ecg_link_stats_note_fifo_put(void)
{
    unsigned int key = irq_lock();

    link_stats.pub.pkt_fifo_put++;
    link_stats.fifo_depth++;
    if (link_stats.fifo_depth > link_stats.pub.fifo_high_watermark) {
        link_stats.pub.fifo_high_watermark = link_stats.fifo_depth;
    }

    irq_unlock(key);
    link_stats_log_if_due(false);
}

void svc_ecg_link_stats_note_fifo_drop(void)
{
    unsigned int key = irq_lock();
    link_stats.pub.pkt_fifo_drop++;
    irq_unlock(key);
    link_stats_log_if_due(false);
}

void svc_ecg_link_stats_note_fifo_take(void)
{
    unsigned int key = irq_lock();

    if (link_stats.fifo_depth > 0) {
        link_stats.fifo_depth--;
    }

    irq_unlock(key);
}

void svc_ecg_link_stats_note_notify_result(bool ok)
{
    unsigned int key = irq_lock();

    if (ok) {
        link_stats.pub.pkt_notify_ok++;
    } else {
        link_stats.pub.pkt_notify_fail++;
    }

    irq_unlock(key);
    link_stats_log_if_due(false);
}

void svc_ecg_link_stats_note_pool_exhaust(void)
{
    unsigned int key = irq_lock();
    link_stats.pub.pool_exhaust_count++;
    irq_unlock(key);
    link_stats_log_if_due(false);
}

void svc_ecg_link_stats_log_now(void)
{
    link_stats_log_if_due(true);
}

/* ============================================================================
 * Simulation
 * ========================================================================== */

/** @brief 模拟模式下的 DRDY 定时器 */
static struct k_timer sim_drdy_timer;

/**
 * @brief 模拟 DRDY 脉冲
 *
 * 250Hz 时每 4 ms 触发一次，500Hz 时每 2 ms 触发一次。
 */
static void sim_drdy_timer_handler(struct k_timer *timer)
{
    ARG_UNUSED(timer);

    if (acq_running) {
        k_sem_give(&acq_sem);
    }
}

/**
 * @brief 模拟正弦表
 *
 * 用查表代替 sin()，避免在采集线程里引入浮点开销。
 */
static const int32_t sim_sine_table[64] = {
        0,   19467,   38730,   57633,   76040,   93634,
   110350,  125977,  140424,  153504,  165129,  175159,
   183495,  190067,  194759,  197618,  198575,  197618,
   194759,  190067,  183495,  175159,  165129,  153504,
   140424,  125977,  110350,   93634,   76040,   57633,
    38730,   19467,        0,  -19467,  -38730,  -57633,
   -76040,  -93634, -110350, -125977, -140424, -153504,
  -165129, -175159, -183495, -190067, -194759, -197618,
  -198575, -197618, -194759, -190067, -183495, -175159,
  -165129, -153504, -140424, -125977, -110350,  -93634,
   -76040,  -57633,  -38730,  -19467,
};

/** @brief 模拟采样的相位累计器 */
static uint32_t sim_phase;

/**
 * @brief 生成一个模拟样点
 *
 * @return 24-bit 有符号模拟值
 */
static int32_t generate_sim_sample(void)
{
    int32_t val = sim_sine_table[sim_phase % 64];
    sim_phase++;
    return val;
}

/* ============================================================================
 * Sampling state
 * ========================================================================== */

/** @brief 当前采样率，默认 250Hz */
static uint8_t current_rate = ECG_SAMPLE_RATE_250HZ;

/** @brief 一包内的样点暂存区 */
static int32_t sample_buf[ECG_SAMPLES_PER_PACKET];

/** @brief 当前包已累计的样点数 */
static uint16_t sample_count;

/** @brief 发包序号 */
static uint16_t packet_seq;

/* ============================================================================
 * DRDY ISR
 * ========================================================================== */

/**
 * @brief DRDY GPIO 中断回调
 *
 * ISR 中只发信号，不做 SPI 读操作。
 */
static void drdy_isr_handler(uint8_t pin, void *user_data)
{
    ARG_UNUSED(pin);
    ARG_UNUSED(user_data);

    if (acq_running) {
        k_sem_give(&acq_sem);
    }
}

/* ============================================================================
 * Acquisition thread
 * ========================================================================== */

static void ecg_acq_thread(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    LOG_INF("ECG acquisition thread started");

    while (1) {
        /* 等待 DRDY 或 stop 信号。 */
        k_poll(poll_events, ARRAY_SIZE(poll_events), K_FOREVER);

        if (poll_events[1].state == K_POLL_STATE_SIGNALED) {
            k_poll_signal_reset(&stop_signal);
            poll_events[1].state = K_POLL_STATE_NOT_READY;

            /* 清掉残留 sem，避免下次恢复线程后误触发。 */
            k_sem_reset(&acq_sem);
            poll_events[0].state = K_POLL_STATE_NOT_READY;
            acq_running = false;

            /* 通知 stop 方已收尾，再挂起自己。 */
            k_sem_give(&stop_ack_sem);
            k_thread_suspend(k_current_get());
            continue;
        }

        /*
         * k_poll 只负责检测事件，不会消费 sem。
         * 这里手动 take 一次，把这次 DRDY 消耗掉。
         */
        k_sem_take(&acq_sem, K_NO_WAIT);
        poll_events[0].state = K_POLL_STATE_NOT_READY;

        if (!acq_running) {
            continue;
        }

        int32_t sample;

        if (simulation_mode) {
            sample = generate_sim_sample();
        } else {
            int ret = drv_afe_read_sample(&sample);
            if (ret != 0) {
                LOG_WRN("SPI read failed");
                continue;
            }
        }

        sample_buf[sample_count] = sample;
        sample_count++;

        if (sample_count >= ECG_SAMPLES_PER_PACKET) {
            bool recording_mode = svc_storage_is_recording();
            ecg_pkt_t *pkt = pkt_alloc();

            if (pkt) {
                /* 先写 16-bit 包序号，小端。 */
                int offset = 0;
                common_put_le16(&pkt->data[offset], packet_seq);
                offset += ECG_SEQ_SIZE;

                /* 再写 20 个 24-bit 样点，小端。 */
                for (int i = 0; i < ECG_SAMPLES_PER_PACKET; i++) {
                    common_put_le24(&pkt->data[offset], sample_buf[i]);
                    offset += ECG_SAMPLE_SIZE;
                }

                pkt->data_len = offset;

                if (recording_mode) {
                    if (svc_storage_write_packet(pkt) != 0) {
                        LOG_ERR("Storage write failed, dropping packet");
                    }
                    pkt_free(pkt);
                } else {
                    svc_ecg_link_stats_note_pkt_generated();
                    k_fifo_put(&acq_fifo, pkt);
                    svc_ecg_link_stats_note_fifo_put();
                }
            } else {
                if (!recording_mode) {
                    svc_ecg_link_stats_note_pool_exhaust();
                    svc_ecg_link_stats_note_fifo_drop();
                }

                /* 池满时限频打印，避免日志本身造成干扰。 */
                int64_t now = k_uptime_get();
                if (now >= next_pool_exhaust_log_ms) {
                    next_pool_exhaust_log_ms = now + ECG_POOL_EXHAUST_LOG_PERIOD_MS;
                    LOG_WRN("Packet pool full, dropping samples");
                }
            }

            packet_seq++;
            sample_count = 0;
        }
    }
}

/* ============================================================================
 * Public API
 * ========================================================================== */

int svc_ecg_acq_init(void)
{
    /*
     * acq_sem 上限固定为 1。
     * 这里把 DRDY 当作“有新数据可读”的边沿通知，而不是累计计数。
     */
    k_sem_init(&acq_sem, 0, 1);
    k_sem_init(&stop_ack_sem, 0, 1);
    k_fifo_init(&acq_fifo);
    k_poll_signal_init(&stop_signal);

    k_poll_event_init(&poll_events[0],
                      K_POLL_TYPE_SEM_AVAILABLE, K_POLL_MODE_NOTIFY_ONLY,
                      &acq_sem);
    k_poll_event_init(&poll_events[1],
                      K_POLL_TYPE_SIGNAL, K_POLL_MODE_NOTIFY_ONLY,
                      &stop_signal);

    for (int i = 0; i < PKT_POOL_COUNT; i++) {
        pkt_used[i] = 0;
    }

    sample_count = 0;
    packet_seq = 0;
    acq_running = false;
    simulation_mode = false;
    svc_ecg_link_stats_reset();

    k_timer_init(&sim_drdy_timer, sim_drdy_timer_handler, NULL);

    int ret = drv_gpio_register_isr(drv_afe_get_drdy_pin(), DRV_GPIO_EDGE_FALLING,
                                    drdy_isr_handler, NULL);
    if (ret != 0) {
        LOG_ERR("Failed to register DRDY ISR");
        return -1;
    }

    /* 线程创建后先挂起，start 时再 resume。 */
    acq_tid = k_thread_create(&acq_thread_data, acq_thread_stack,
                              K_THREAD_STACK_SIZEOF(acq_thread_stack),
                              ecg_acq_thread, NULL, NULL, NULL,
                              ECG_ACQ_THREAD_PRIORITY, 0, K_NO_WAIT);

    k_thread_name_set(acq_tid, "ecg_acq");
    k_thread_suspend(acq_tid);

    LOG_INF("ECG acquisition service initialized");
    return 0;
}

int svc_ecg_acq_start(void)
{
    LOG_INF("Starting ECG acquisition");

    sample_count = 0;
    packet_seq = 0;
    acq_running = true;
    svc_ecg_link_stats_reset();

    if (simulation_mode) {
        sim_phase = 0;
        uint32_t period_us = (current_rate == ECG_SAMPLE_RATE_500HZ) ? 2000 : 4000;
        k_timer_start(&sim_drdy_timer, K_USEC(period_us), K_USEC(period_us));
        LOG_INF("ECG simulation started (%s, %u us period)",
                current_rate == ECG_SAMPLE_RATE_500HZ ? "500Hz" : "250Hz",
                period_us);
    } else {
        drv_afe_set_sample_rate(current_rate);
        drv_afe_start_convert();
    }

    k_thread_resume(acq_tid);

    return 0;
}

int svc_ecg_acq_stop(void)
{
    LOG_INF("Stopping ECG acquisition");

    /* 先停数据源，再唤醒线程收尾。 */
    if (simulation_mode) {
        k_timer_stop(&sim_drdy_timer);
    } else {
        drv_afe_stop_convert();
    }

    k_sem_reset(&stop_ack_sem);
    k_poll_signal_raise(&stop_signal, 1);

    /* 采集线程正常情况下会在 200 ms 内完成挂起。 */
    k_sem_take(&stop_ack_sem, K_MSEC(200));

    svc_ecg_link_stats_log_now();

    /* stop 后把残留 FIFO 清干净，避免占住包池。 */
    ecg_pkt_t *pkt;
    while ((pkt = k_fifo_get(&acq_fifo, K_NO_WAIT)) != NULL) {
        svc_ecg_link_stats_note_fifo_take();
        pkt_free(pkt);
    }

    return 0;
}

struct k_fifo *svc_ecg_acq_get_fifo(void)
{
    return &acq_fifo;
}

void svc_ecg_acq_free_pkt(ecg_pkt_t *pkt)
{
    pkt_free(pkt);
}

void svc_ecg_acq_set_sample_rate(uint8_t rate)
{
    current_rate = rate;
}

void svc_ecg_acq_set_simulation(bool enable)
{
    simulation_mode = enable;
    LOG_INF("Simulation mode %s", enable ? "enabled" : "disabled");
}

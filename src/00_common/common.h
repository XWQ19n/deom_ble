/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file common.h
 * @brief 通用基础层入口
 *
 * 这里只放跨层共享、稳定、尽量不带业务语义的基础定义。
 * 当前主要提供统一返回码 `hal_status_t`。
 *
 * 适合放在这里的内容：
 * - 通用返回码
 * - 基础类型或轻量公共宏
 *
 * 不适合放在这里的内容：
 * - ECG/BLE 业务协议
 * - UUID、命令字、状态机
 * - 具体模块私有结构
 */

#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ============================================================================
 * Common status codes
 * ========================================================================== */

/**
 * @brief 通用 HAL 返回码
 *
 * 供 HAL/DRV 以及上层调用路径统一使用。
 */
typedef enum {
    HAL_OK       =  0,
    HAL_ERROR    = -1,
    HAL_BUSY     = -2,
    HAL_TIMEOUT  = -3,
    HAL_INVALID  = -4,
} hal_status_t;

#endif /* COMMON_H */

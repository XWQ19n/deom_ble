/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file svc_storage.h
 * @brief ECG Storage Service - ECG 存储服务接口
 *
 * 管理 ECG 数据的文件存储：
 * - 开始/停止录制
 * - 写入 ECG 数据包
 * - 列出/删除/读取录制文件
 * - 查询存储状态
 */

#ifndef SVC_STORAGE_H
#define SVC_STORAGE_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * Recording State - 录制状态
 * ============================================================================ */

/**
 * @brief 检查是否正在录制
 *
 * @return true 正在录制
 *         false 未在录制
 */
bool svc_storage_is_recording(void);

/* ============================================================================
 * Recording Control - 录制控制
 * ============================================================================ */

/**
 * @brief 开始录制
 *
 * 创建新文件并开始写入 ECG 数据。
 * 文件命名: ECG_YYYYMMDD_HHMMSS.bin
 *
 * @return 0 成功
 *         -1 失败（存储未初始化、空间不足等）
 */
int svc_storage_start_recording(void);

/**
 * @brief 停止录制
 *
 * 关闭当前录制文件。
 *
 * @return 0 成功
 *         -1 失败
 */
int svc_storage_stop_recording(void);

/**
 * @brief 写入 ECG 数据包
 *
 * 将一个 ECG 数据包写入当前录制文件。
 *
 * @param pkt 数据包指针
 * @return 0 成功
 *         -1 失败（未在录制、写入错误等）
 */
int svc_storage_write_packet(const void *pkt);

/* ============================================================================
 * File Management - 文件管理
 * ============================================================================ */

/**
 * @brief 列出所有录制文件
 *
 * 通过回调函数返回文件列表。
 *
 * @param callback 文件名回调
 * @return 文件数量, 或负值表示错误
 */
typedef void (*svc_storage_file_cb_t)(const char *filename);
int svc_storage_list_recordings(svc_storage_file_cb_t callback);

/**
 * @brief 获取录制文件数量
 *
 * @return 文件数量
 */
int svc_storage_get_recording_count(void);

/**
 * @brief 按索引获取文件名
 *
 * @param index 文件索引 (0 ~ count-1)
 * @param out_filename 输出文件名缓冲区
 * @param len 缓冲区大小
 * @return 0 成功
 *         -1 索引无效
 */
int svc_storage_get_file_by_index(int index, char *out_filename, size_t len);

/**
 * @brief 刷新文件列表缓存
 *
 * 调用后可通过 get_file_by_index 获取文件名。
 *
 * @return 文件数量, 或负值表示错误
 */
int svc_storage_refresh_file_list(void);

/**
 * @brief 获取文件信息
 *
 * @param filename 文件名
 * @param out_size 输出文件大小
 * @return 0 成功
 *         -1 文件不存在
 */
int svc_storage_get_file_info(const char *filename, uint32_t *out_size);

/**
 * @brief 删除录制文件
 *
 * @param filename 文件名
 * @return 0 成功
 *         -1 失败
 */
int svc_storage_delete_recording(const char *filename);

/**
 * @brief 删除所有录制文件
 *
 * @return 删除的文件数量, 或负值表示错误
 */
int svc_storage_delete_all_recordings(void);

/* ============================================================================
 * Storage Status - 存储状态
 * ============================================================================ */

/**
 * @brief 获取剩余空间
 *
 * @return 剩余空间 (字节)
 */
uint32_t svc_storage_get_free_space(void);

/**
 * @brief 获取总容量
 *
 * @return 总容量 (字节)
 */
uint32_t svc_storage_get_total_space(void);

/**
 * @brief 获取录制文件数量
 *
 * @return 文件数量
 */
int svc_storage_get_recording_count(void);

/* ============================================================================
 * Time Synchronization - 时间同步
 * ============================================================================ */

/**
 * @brief 设置当前时间
 *
 * 用于生成时间戳文件名。
 *
 * @param year 年 (2020-2099)
 * @param month 月 (1-12)
 * @param day 日 (1-31)
 * @param hour 时 (0-23)
 * @param minute 分 (0-59)
 * @param second 秒 (0-59)
 */
void svc_storage_set_time(uint16_t year, uint8_t month, uint8_t day,
                          uint8_t hour, uint8_t minute, uint8_t second);

/* ============================================================================
 * Initialization - 初始化
 * ============================================================================ */

/**
 * @brief 初始化存储服务
 *
 * 挂载文件系统。
 *
 * @return 0 成功
 *         -1 失败
 */
int svc_storage_init(void);

#endif /* SVC_STORAGE_H */

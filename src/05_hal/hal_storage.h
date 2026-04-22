/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file hal_storage.h
 * @brief Storage Abstraction Layer - 存储抽象层接口
 *
 * 定义文件系统抽象接口，使上层服务层不依赖具体文件系统实现。
 * 换芯片时只需替换驱动层实现。
 */

#ifndef HAL_STORAGE_H
#define HAL_STORAGE_H

#include "00_common/common.h"

/* ============================================================================
 * File Open Flags - 文件打开标志
 * ============================================================================ */

#define HAL_STORAGE_O_READ    (1 << 0)  /* 只读 */
#define HAL_STORAGE_O_WRITE   (1 << 1)  /* 只写 */
#define HAL_STORAGE_O_RDWR    (1 << 2)  /* 读写 */
#define HAL_STORAGE_O_CREAT   (1 << 3)  /* 不存在则创建 */
#define HAL_STORAGE_O_APPEND  (1 << 4)  /* 追加写入 */
#define HAL_STORAGE_O_TRUNC   (1 << 5)  /* 清空文件 */

/* ============================================================================
 * HAL Storage Interface - 存储接口
 * ============================================================================ */

/**
 * @brief 初始化文件系统
 *
 * 挂载 LittleFS 到 storage_partition。
 *
 * @return HAL_OK 成功
 *         HAL_ERROR 挂载失败
 */
hal_status_t hal_storage_init(void);

/**
 * @brief 反初始化文件系统
 *
 * 卸载文件系统。
 *
 * @return HAL_OK 成功
 */
hal_status_t hal_storage_deinit(void);

/**
 * @brief 打开文件
 *
 * @param path 文件路径 (如 "/lfs/ecg_20260413_143000.bin")
 * @param flags 打开标志 (HAL_STORAGE_O_*)
 * @return 文件描述符 (>=0), 或负值表示错误
 */
int hal_storage_file_open(const char *path, int flags);

/**
 * @brief 关闭文件
 *
 * @param fd 文件描述符
 * @return HAL_OK 成功
 *         HAL_ERROR 失败
 */
hal_status_t hal_storage_file_close(int fd);

/**
 * @brief 写入文件
 *
 * @param fd 文件描述符
 * @param data 数据缓冲区
 * @param len 数据长度
 * @return 实际写入字节数, 或负值表示错误
 */
int hal_storage_file_write(int fd, const uint8_t *data, uint16_t len);

/**
 * @brief 读取文件
 *
 * @param fd 文件描述符
 * @param buf 数据缓冲区
 * @param len 要读取的字节数
 * @return 实际读取字节数, 0 表示 EOF, 或负值表示错误
 */
int hal_storage_file_read(int fd, uint8_t *buf, uint16_t len);

/**
 * @brief 定位文件读写位置
 *
 * @param fd 文件描述符
 * @param offset 偏移量（字节）
 * @return HAL_OK 成功
 *         HAL_ERROR 失败
 */
hal_status_t hal_storage_file_seek(int fd, uint32_t offset);

/**
 * @brief 删除文件
 *
 * @param path 文件路径
 * @return HAL_OK 成功
 *         HAL_ERROR 失败
 */
hal_status_t hal_storage_file_delete(const char *path);

/**
 * @brief 文件是否存在
 *
 * @param path 文件路径
 * @return true 文件存在
 *         false 文件不存在
 */
bool hal_storage_file_exists(const char *path);

/**
 * @brief 获取文件大小
 *
 * @param path 文件路径
 * @return 文件大小 (字节), 或负值表示错误
 */
int hal_storage_file_size(const char *path);

/**
 * @brief 列出目录中的文件
 *
 * @param path 目录路径
 * @param callback 每个文件名调用此回调函数
 * @param context 用户上下文指针传递给回调
 * @return HAL_OK 成功
 *         HAL_ERROR 失败
 */
typedef void (*hal_storage_list_cb_t)(const char *filename, void *context);
hal_status_t hal_storage_list(const char *path, hal_storage_list_cb_t callback, void *context);

/**
 * @brief 获取剩余空间
 *
 * @return 剩余空间 (字节), 0 表示失败
 */
uint32_t hal_storage_get_free_space(void);

/**
 * @brief 获取文件系统总容量
 *
 * @return 总容量 (字节), 0 表示失败
 */
uint32_t hal_storage_get_total_space(void);

#endif /* HAL_STORAGE_H */

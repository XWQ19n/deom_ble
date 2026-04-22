/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_storage.h
 * @brief Storage Device Driver Interface - 存储设备驱动接口
 *
 * DRV 层存储封装，SRV 层通过此接口访问文件系统。
 * 内部调用 HAL Storage 接口，屏蔽硬件细节。
 */

#ifndef DRV_STORAGE_H
#define DRV_STORAGE_H

#include <stdint.h>
#include <stdbool.h>

/* 文件打开标志 */
#define DRV_STORAGE_O_READ    (1 << 0)
#define DRV_STORAGE_O_WRITE   (1 << 1)
#define DRV_STORAGE_O_RDWR    (1 << 2)
#define DRV_STORAGE_O_CREAT   (1 << 3)
#define DRV_STORAGE_O_APPEND  (1 << 4)
#define DRV_STORAGE_O_TRUNC   (1 << 5)

/**
 * @brief 初始化存储设备
 * @return 0 成功, -1 失败
 */
int drv_storage_init(void);

/**
 * @brief 打开文件
 * @return 文件描述符 (>=0), 或负值表示错误
 */
int drv_storage_file_open(const char *path, int flags);

/**
 * @brief 关闭文件
 * @return 0 成功, -1 失败
 */
int drv_storage_file_close(int fd);

/**
 * @brief 写入文件
 * @return 实际写入字节数, 或负值表示错误
 */
int drv_storage_file_write(int fd, const uint8_t *data, uint16_t len);

/**
 * @brief 读取文件
 * @return 实际读取字节数, 或负值表示错误
 */
int drv_storage_file_read(int fd, uint8_t *buf, uint16_t len);

/**
 * @brief 定位文件读写位置
 * @return 0 成功, -1 失败
 */
int drv_storage_file_seek(int fd, uint32_t offset);

/**
 * @brief 删除文件
 * @return 0 成功, -1 失败
 */
int drv_storage_file_delete(const char *path);

/**
 * @brief 检查文件是否存在
 */
bool drv_storage_file_exists(const char *path);

/**
 * @brief 获取文件大小
 * @return 文件大小 (字节), 或负值表示错误
 */
int drv_storage_file_size(const char *path);

/** @brief 文件列表回调 */
typedef void (*drv_storage_list_cb_t)(const char *filename, void *context);

/**
 * @brief 列出目录中的文件
 * @return 0 成功, -1 失败
 */
int drv_storage_list(const char *path, drv_storage_list_cb_t callback, void *context);

/**
 * @brief 获取剩余空间 (字节)
 */
uint32_t drv_storage_get_free_space(void);

/**
 * @brief 获取总容量 (字节)
 */
uint32_t drv_storage_get_total_space(void);

#endif /* DRV_STORAGE_H */

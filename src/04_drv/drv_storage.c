/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file drv_storage.c
 * @brief Storage Device Driver - 存储设备驱动实现
 *
 * 封装 HAL Storage 接口，供 SRV 层调用。
 * SRV 层不直接 include hal_storage.h。
 */

#include <zephyr/logging/log.h>

#include "04_drv/drv_storage.h"
#include "05_hal/hal_storage.h"

LOG_MODULE_REGISTER(drv_storage, CONFIG_LOG_DEFAULT_LEVEL);

int drv_storage_init(void)
{
    hal_status_t ret = hal_storage_init();
    return (ret == HAL_OK) ? 0 : -1;
}

int drv_storage_file_open(const char *path, int flags)
{
    /* DRV 标志直接映射到 HAL 标志 (值相同) */
    return hal_storage_file_open(path, flags);
}

int drv_storage_file_close(int fd)
{
    hal_status_t ret = hal_storage_file_close(fd);
    return (ret == HAL_OK) ? 0 : -1;
}

int drv_storage_file_write(int fd, const uint8_t *data, uint16_t len)
{
    return hal_storage_file_write(fd, data, len);
}

int drv_storage_file_read(int fd, uint8_t *buf, uint16_t len)
{
    return hal_storage_file_read(fd, buf, len);
}

int drv_storage_file_seek(int fd, uint32_t offset)
{
    hal_status_t ret = hal_storage_file_seek(fd, offset);
    return (ret == HAL_OK) ? 0 : -1;
}

int drv_storage_file_delete(const char *path)
{
    hal_status_t ret = hal_storage_file_delete(path);
    return (ret == HAL_OK) ? 0 : -1;
}

bool drv_storage_file_exists(const char *path)
{
    return hal_storage_file_exists(path);
}

int drv_storage_file_size(const char *path)
{
    return hal_storage_file_size(path);
}

int drv_storage_list(const char *path, drv_storage_list_cb_t callback, void *context)
{
    hal_status_t ret = hal_storage_list(path, (hal_storage_list_cb_t)callback, context);
    return (ret == HAL_OK) ? 0 : -1;
}

uint32_t drv_storage_get_free_space(void)
{
    return hal_storage_get_free_space();
}

uint32_t drv_storage_get_total_space(void)
{
    return hal_storage_get_total_space();
}

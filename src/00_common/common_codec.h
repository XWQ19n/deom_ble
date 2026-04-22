/*
 * Copyright (c) 2026
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file common_codec.h
 * @brief 通用字节编解码工具
 *
 * 这里只放跨层可复用、与具体业务无关的轻量编解码函数。
 */

#ifndef COMMON_CODEC_H
#define COMMON_CODEC_H

#include <stdint.h>

/**
 * @brief 以 little-endian 写入 16-bit 值
 *
 * @param buf 目标缓冲区，至少 2 字节
 * @param value 待写入值
 */
static inline void common_put_le16(uint8_t *buf, uint16_t value)
{
    buf[0] = (uint8_t)(value & 0xFF);
    buf[1] = (uint8_t)((value >> 8) & 0xFF);
}

/**
 * @brief 以 little-endian 写入 24-bit 值
 *
 * 只写低 24 bit，适合 ECG 样点这类 3 字节字段。
 *
 * @param buf 目标缓冲区，至少 3 字节
 * @param value 待写入值
 */
static inline void common_put_le24(uint8_t *buf, int32_t value)
{
    buf[0] = (uint8_t)(value & 0xFF);
    buf[1] = (uint8_t)((value >> 8) & 0xFF);
    buf[2] = (uint8_t)((value >> 16) & 0xFF);
}

/**
 * @brief 转换为 1 字节 BCD
 *
 * @param value 0-99 的十进制值
 * @return BCD 编码结果
 */
static inline uint8_t common_to_bcd8(uint8_t value)
{
    return (uint8_t)(((value / 10) << 4) | (value % 10));
}

/**
 * @brief 从 1 字节 BCD 还原十进制
 *
 * @param value BCD 编码值
 * @return 十进制结果
 */
static inline uint8_t common_from_bcd8(uint8_t value)
{
    return (uint8_t)(((value >> 4) * 10) + (value & 0x0F));
}

#endif /* COMMON_CODEC_H */

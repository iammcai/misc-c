/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    dbuf.h
 * @brief   dynamic buf头文件
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-11-13
 * @version 1.0
 *
 * @note    适用于不定长buf，针对小对象做栈变量优化
 *
 * @history
 *   1.0 | 2026-11-13 | cai | Initial creation.
 */

#ifndef __DBUF_H__
#define __DBUF_H__

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <stddef.h>
#include <assert.h>

#include "plat/compiler.h"
#include "plat/error.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// 小对象大小阈值
#define BUF_SSO_SIZE        (104)

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// dbuf类型定义
typedef struct
{
    char *data;         // 指向buffer
    size_t size;        // 当前使用
    size_t cap;         // 容量
    char local_buf[BUF_SSO_SIZE];       // 小对象使用栈变量
}dbuf_t;
static_assert(sizeof(dbuf_t) == 128, "sizeof dbuf_t must be 128B");

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//

/**
 * @brief       初始化dbuf
 * 
 * @param[in]   dbuf
 * 
 * @retval      error code
 */
extern error_code_e dbuf_init(dbuf_t *buf);

/**
 * @brief       销毁dbuf
 * 
 * @param[in]   buf
 * 
 * @retval      error code
 */
extern error_code_e dbuf_destroy(dbuf_t *buf);

/**
 * @brief       清除buf内容，不释放内存
 * 
 * @param[in]   buf
 * 
 * @retval      error code
 */
extern error_code_e dbuf_clear(dbuf_t *buf);

/**
 * @brief       追加内容
 * 
 * @param[in]   buf
 * @param[in]   data
 * @param[in]   len     - len of data
 * 
 * @retval      error code
 */
extern error_code_e dbuf_append(dbuf_t *buf, const void *data, size_t len);

/**
 * @brief       追加字符串
 * 
 * @param[in]   buf
 * @param[in]   str
 * 
 * @retval      error code
 */
extern error_code_e dbuf_append_string(dbuf_t *buf, const char *str);

/**
 * @brief       结束buffer，添加\0使得可以像字符串一样
 * 
 * @param[in]   buf
 * 
 * @retval      error code
 */
extern error_code_e dbuf_terminate(dbuf_t *buf);

/**
 * @brief       snprintf追加到buf
 */
error_code_e dbuf_append_snprintf(dbuf_t *buf, const char *fmt, ...);

/**
 * @brief       获取buffer指针
 * 
 * @param[in]   buf
 * 
 * @retval      ptr to buffer
 */
extern char* dbuf_get_buffer(dbuf_t *buf);

/**
 * @brief       获取buffer长度
 * 
 * @param[in]   buf
 * 
 * @retval      size of buffer
 */
extern size_t dbuf_get_size(dbuf_t *buf);

/**
 * @brief       非消费式读取
 * 
 * @param[in]   buf
 * @param[in]   dest
 * @param[in]   size    - size of dest，需要读取的长度
 * 
 * @retval      error code
 */
extern error_code_e dbuf_peek(dbuf_t *buf, char *dest, size_t size);

/**
 * @brief       消费式读取
 * 
 * @param[in]   buf
 * @param[in]   dest    - if dest is not NULL, copy into dest
 * @param[in]   size    - 需要消费的长度
 * 
 * @retval      error code
 */
extern error_code_e dbuf_read(dbuf_t *buf, char *dest, size_t size);

/**
 * @brief       深拷贝buffer
 * 
 * @param[in]   dbuf
 * @param[out]  dest
 * @param[in]   size    - size of dest
 * 
 * @retval      error code
 */
extern error_code_e dbuf_copy_buffer(dbuf_t *buf, char *dest, size_t size);

/**
 * @brief       dbuf module init
 */
extern void dbuf_module_init();

#endif
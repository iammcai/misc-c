/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    dbuf.c
 * @brief   dynamic buf实现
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

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>

#include "dbuf/dbuf.h"
#include "mp/mp_nonfixed.h"
#define DEBUG_MOD_ID_SET        (DEBUG_MOD_DBUF)
#include "plat/debug.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// dbuf内存池大小，512KB
#define DBUF_MP_SIZE        (64 << 10)

// dbuf扩容因子
#define DBUF_GROW_FACTOR    (2)

// 判断buffer是否在栈上
#define dbuf_is_local(buf)  ((buf)->data == (buf)->local_buf)

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

/**
 * @brief       dbuf扩容
 * 
 * @param[in]   buf
 * @param[in]   cap_need        - need how many cap?
 * 
 * @retval      error code
 */
static error_code_e _dbuf_grow(dbuf_t *buf, size_t cap_need);

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// dbuf内存池
declare_mp_nonfixed(dbuf, DBUF_MP_SIZE)

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

static error_code_e _dbuf_grow(dbuf_t *buf, size_t cap_need)
{
    pfm_ensure_ret(buf, ERR_BAD_PARAM);

    if(buf->cap >= cap_need)        // 当前cap充足，不需要进行扩容
        return ERR_NO_ERROR;

    size_t cap_new = buf->cap;
    while(cap_new < cap_need)
        cap_new *= DBUF_GROW_FACTOR;

    // 获取扩容后的buf
    char *buf_new = mp_nonfixed_node_get(dbuf, cap_new);
    if(!buf_new)
        return ERR_NO_MEM;

    // 原来内容进行迁移
    memcpy(buf_new, buf->data, buf->size);
    // 如果之前的不在栈上，需要释放
    if(!dbuf_is_local(buf))
        mp_nonfixed_node_put(buf->data);
    // 修改指针和cap
    buf->data = buf_new;
    buf->cap = cap_new;

    return ERR_NO_ERROR;
}

error_code_e dbuf_init(dbuf_t *buf)
{
    pfm_ensure_ret(buf, ERR_BAD_PARAM);

    buf->data = buf->local_buf;
    buf->size = 0;
    buf->cap = BUF_SSO_SIZE;

    return ERR_NO_ERROR;
}

error_code_e dbuf_destroy(dbuf_t *buf)
{
    pfm_ensure_ret(buf, ERR_BAD_PARAM);

    // 如果buffer当前不在栈上，需要释放
    if(!dbuf_is_local(buf))
        mp_nonfixed_node_put(buf->data);
    buf->data = buf->local_buf;
    buf->size = 0;
    buf->cap = BUF_SSO_SIZE;

    return ERR_NO_ERROR;
}

error_code_e dbuf_clear(dbuf_t *buf)
{
    pfm_ensure_ret(buf, ERR_BAD_PARAM);

    buf->size = 0;

    return ERR_NO_ERROR;
}

error_code_e dbuf_append(dbuf_t *buf, const void *data, size_t len)
{
    pfm_ensure_ret(buf && data && len, ERR_BAD_PARAM);

    pfm_ensure_ret(ERR_NO_ERROR == _dbuf_grow(buf, buf->size + len), ERR_NO_MEM);       // 扩容

    memcpy(buf->data + buf->size, data, len);
    buf->size += len;

    return ERR_NO_ERROR;
}

error_code_e dbuf_append_string(dbuf_t *buf, const char *str)
{
    return dbuf_append(buf, str, strlen(str));
}

error_code_e dbuf_terminate(dbuf_t *buf)
{
    error_code_e ret = _dbuf_grow(buf, buf->size + 1);
    if(ret != ERR_NO_ERROR)
        return ret;
    
    buf->data[buf->size] = '\0'; // 写入 \0，但不改变 size
    return ERR_NO_ERROR;
}

error_code_e dbuf_append_snprintf(dbuf_t *buf, const char *fmt, ...)
{
    pfm_ensure_ret(buf && fmt, ERR_BAD_PARAM);

    va_list args, args_copy;
    va_start(args, fmt);
    va_copy(args_copy, args);   // 必须拷贝一份，第一次调用会消耗args

    // 探测需要的长度，不实际写入
    int needed = vsnprintf(NULL, 0, fmt, args);
    va_end(args);

    if(unlikely(needed < 0))
    {
        va_end(args_copy);
        return ERR_BAD_PARAM;   // 格式化字符串有语法错误
    }

    error_code_e ret = _dbuf_grow(buf, buf->size + (size_t)needed + 1);
    if(ret != ERR_NO_ERROR)
    {
        va_end(args_copy);
        return ret;
    }

    // 真正将格式化内容写入到buffer的尾部
    vsnprintf(buf->data + buf->size, (size_t)needed + 1, fmt, args_copy);
    va_end(args_copy);

    // 更新有效长度
    buf->size += (size_t)needed;

    return ERR_NO_ERROR;
}

char* dbuf_get_buffer(dbuf_t *buf)
{
    return buf ? buf->data : NULL;
}

size_t dbuf_get_size(dbuf_t *buf)
{
    return buf ? buf->size : 0;
}

error_code_e dbuf_peek(dbuf_t *buf, char *dest, size_t size)
{
    pfm_ensure_ret(buf && dest && size <= buf->size && size > 0, ERR_BAD_PARAM);

    memcpy(dest, buf->data, size);

    return ERR_NO_ERROR;
}

error_code_e dbuf_read(dbuf_t *buf, char *dest, size_t size)
{
    pfm_ensure_ret(buf && size <= buf->size && size > 0, ERR_BAD_PARAM);

    if(dest)
        memcpy(dest, buf->data, size);
    
    // 剩余数据迁移
    size_t remain = buf->size - size;
    if(remain)
        memmove(buf->data, buf->data + size, remain);
    buf->size = remain;

    return ERR_NO_ERROR;
}

error_code_e dbuf_copy_buffer(dbuf_t *buf, char *dest, size_t size)
{
    pfm_ensure_ret(buf && dest && size >= buf->size, ERR_BAD_PARAM);

    if(buf->size)
        memcpy(dest, buf->data, buf->size);

    return ERR_NO_ERROR;
}

void dbuf_module_init()
{
    // 注册内存池
    mp_nonfixed_register(dbuf);
}
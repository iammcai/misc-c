/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    sort.c
 * @brief   排序实现
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-12-10
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-12-10 | cai | Initial creation.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include "sort/sort.h"
#define DEBUG_MOD_ID_SET        (DEBUG_MOD_SORT)
#include "plat/debug.h"
#include "mp/mp.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// 变量大小阈值，低于阈值的直接用栈内存
#define SORT_VAR_SIZE_THRESHOLD     (256)

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 排序函数签名
typedef error_code_e (*sort_t)(void *arr, size_t len, size_t size, sort_cmp_t cmp);

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//
/**
 * @brief       insert sort
 */
static error_code_e _sort_by_insert(void *arr, size_t len, size_t size, sort_cmp_t cmp);

/**
 * @brief       quick sort
 */
static error_code_e _sort_by_quick(void *arr, size_t len, size_t size, sort_cmp_t cmp);

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// 全局排序算法注册表
static sort_t g_sort_ops[SORT_TYPE_COUNT] = {
    [SORT_TYPE_INSERT] = _sort_by_insert,
    [SORT_TYPE_QUICK] = _sort_by_quick,
};

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

static error_code_e _sort_by_insert(void *arr, size_t len, size_t size, sort_cmp_t cmp)
{
    if(unlikely(len <= 1))
        return ERR_NO_ERROR;

    char temp[SORT_VAR_SIZE_THRESHOLD];
    char *p_temp = NULL;
    if(size > SORT_VAR_SIZE_THRESHOLD)      // 如果是大变量，申请动态内存
    {
        p_temp = mp_calloc(1, size);
        pfm_ensure_ret(p_temp, ERR_NO_MEM);
    }
    else                                    // 小变量用栈内存
        p_temp = temp;

    // 进行插入排序
    for(size_t i = 1; i < len; ++i)
    {
        char *cur = (char *)arr + size * i;
        if(cmp((char *)arr + size * (i - 1), cur) <= 0)
            continue;

        memcpy(p_temp, cur, size);
        size_t j = i;
        while(j > 0 && cmp((char *)arr + size * (j - 1), p_temp) > 0)
            --j;

        memmove((char *)arr + size * (j + 1),
                (char *)arr + size * j,
                (i - j) * size);
        memcpy((char *)arr + size * j, p_temp, size);
    }

    if(p_temp && p_temp != temp)
        mp_free(p_temp, size);

    return ERR_NO_ERROR;
}

static error_code_e _sort_by_quick(void *arr, size_t len, size_t size, sort_cmp_t cmp)
{
    qsort(arr, len, size, cmp);     // 使用stdlib提供的qsort
    return ERR_NO_ERROR;
}

error_code_e _sort(void *arr, size_t len, size_t size, sort_type_e type, sort_cmp_t cmp)
{
    pfm_ensure_ret(arr && type >= 0 && type < SORT_TYPE_COUNT && cmp, ERR_BAD_PARAM);

    // 根据type调用排序函数
    if(likely(g_sort_ops[type]))
        return g_sort_ops[type](arr, len, size, cmp);

    return ERR_NOT_SUPPORT;
}
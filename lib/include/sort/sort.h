/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    sort.h
 * @brief   排序头文件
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

#ifndef __SORT_H__
#define __SORT_H__

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <stdlib.h>

#include "plat/error.h"
#include "plat/compiler.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

//
/**
 * 插入排序，外部调用
 */
#define sort_by_insert(arr, len, size, cmp) \
    _sort(arr, len, size, SORT_TYPE_INSERT, cmp)    \

/**
 * 快速排序，外部调用
 */
#define sort_by_quick(arr, len, size, cmp)  \
    _sort(arr, len, size, SORT_TYPE_QUICK, cmp)     \

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 排序类型枚举
typedef enum{
    SORT_TYPE_INSERT = 0,       // 插入排序
    SORT_TYPE_QUICK,            // 快速排序
    
    SORT_TYPE_COUNT,            // 计数
}sort_type_e;

// 比较算法签名
typedef int (*sort_cmp_t)(const void *d1, const void *d2);

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//
/**
 * @brief       sort
 * 
 * @param[in]   arr     - 需要排序的数组
 * @param[in]   len     - 数组长度
 * @param[in]   size    - 单个数据大小
 * @param[in]   type    - 排序算法类型
 * @param[in]   cmp     - 比较函数
 * 
 * @retval      error code
 * 
 * @note        原地排序，返回ERR_NO_ERROR时，arr本身已完成排序
 */
extern error_code_e _sort(void *arr, size_t len, size_t size, sort_type_e type, sort_cmp_t cmp);

/**
 * @brief       common cmp double
 */
static inline int _cmp_double(const void *d1, const void *d2)
{
    double *dd1 = (double*)d1;
    double *dd2 = (double*)d2;

    if(*dd1 > *dd2)
        return 1;
    else if(*dd1 < *dd2)
        return -1;
    return 0;
}

#endif
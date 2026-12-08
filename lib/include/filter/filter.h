/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    filter.h
 * @brief   滤波头文件
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-12-08
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-12-08 | cai | Initial creation.
 */

#ifndef __FILTER_H__
#define __FILTER_H__

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <stddef.h>

#include "plat/compiler.h"
#include "plat/error.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

/**
 * 声明滤波器，内部用
 */
#define _declare_filter(_name, _type, _args)    \
static filter_t filter ## _name = { \
    .type = _type,  \
    .args = (void*)_args,   \
};  \
static void filter ## _name ## _init(void) attr_ctor(CTOR_PRIO_HIGH);   \
static void filter ## _name ## _init(void)  \
{   \
    filter_init(&filter ## _name);  \
}   \

/**
 * 声明均值滤波器，外部用
 */
#define declare_filter_mean(name, _window)  \
static filter_mean_args_t filter_mean_args_ ## name = { \
    .window = _window,  \
    .size = 0,  \
    .data = NULL,   \
    .index = 0, \
    .sum = 0,   \
};  \
_declare_filter(name, FILTER_TYPE_MEAN, &filter_mean_args_ ## name) \

/**
 * 滤波，外部用
 */
#define filter_filter(name, raw)    \
    filter_filtering(&filter ## _name, raw)     \

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 滤波类型枚举
typedef enum{
    FILTER_TYPE_MEAN = 0,   // 均值滤波

    FILTER_TYPE_COUNT       // 数量
}filter_type_e;

// 滤波器定义
typedef struct{
    filter_type_e type;     // 类型
    void *args;             // 滤波器自有参数
}filter_t;

// 均值滤波参数
typedef struct{
    size_t window;          // 窗口长度
    size_t size;            // 有效数据长度
    double *data;           // 数据数组
    size_t index;           // 当前索引
    double sum;             // 当前和
}filter_mean_args_t;

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

/**
 * @brief       init filter
 * 
 * @param[in]   filter  - 滤波器
 */
extern void filter_init(filter_t *filter);

/**
 * @brief       deinit filter
 * 
 * @param[in]   filter
 */
extern void filter_deinit(filter_t *filter);

/**
 * @brief       filter
 * 
 * @param[in]   filter
 * @param[in]   raw     - 原始数据
 * 
 * @retval      result
 */
extern double filter_filtering(filter_t *filter, double raw);

#endif
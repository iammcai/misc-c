/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    filter.c
 * @brief   滤波实现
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

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include "filter/filter.h"
#define DEBUG_MOD_ID_SET    (DEBUG_MOD_FILTER)
#include "plat/debug.h"
#include "mp/mp.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// 检查filter合法
#define FILTER_IS_VALID(f)  \
    ((f) && ((f)->type >= 0) && ((f)->type < FILTER_TYPE_COUNT))    \

// 均值滤波窗口默认值
#define FILTER_MEAN_WINDOW_DEFAULT      (4)

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 滤波器操作集合定义
typedef struct{
    void (*init)(filter_t *filter);     // 初始化
    void (*deinit)(filter_t *filter);   // 析构
    double (*filter)(filter_t *filter, double raw);     // 滤波
}filter_ops_t;

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

/**
 * @brief       init mean filter
 * 
 * @param[in]   filter
 * 
 * @note        初始化均值滤波器，申请数组内存
 */
static attr_force_inline void _filter_mean_init(filter_t *filter);

/**
 * @brief       deinit mean filter
 * 
 * @param[in]   filter
 * 
 * @note        销毁均值滤波器，释放数组内存
 */
static attr_force_inline void _filter_mean_deinit(filter_t *filter);

/**
 * @brief       filter by mean filter
 * 
 * @param[in]   filter
 * @param[in]   raw     - 原始值
 * 
 * @retval      滤波输出
 * 
 * @note        应用均值滤波
 */
static double _filter_mean_filter(filter_t *filter, double raw);

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// 全局滤波操作表
static filter_ops_t g_filter_ops_table[FILTER_TYPE_COUNT] = {
    [FILTER_TYPE_MEAN] = {
        .init = _filter_mean_init,
        .deinit = _filter_mean_deinit,
        .filter = _filter_mean_filter,
    },
};

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

static inline void _filter_mean_init(filter_t *filter)
{
    filter_mean_args_t *args = (filter_mean_args_t*)filter->args;

    // 修正window
    if(args->window == 0)   args->window = FILTER_MEAN_WINDOW_DEFAULT;
    // 申请数组内存
    args->data = mp_calloc(args->window, sizeof(double));
    pfm_ensure_ret_void(args->data);
}

static inline void _filter_mean_deinit(filter_t *filter)
{
    filter_mean_args_t *args = (filter_mean_args_t*)filter->args;

    // 释放数组内存
    mp_free(args->data, sizeof(double) * args->window);
}

static double _filter_mean_filter(filter_t *filter, double raw)
{
    pfm_ensure_ret(FILTER_IS_VALID(filter), 0);

    // TODO: 消除累计误差
    filter_mean_args_t *args = (filter_mean_args_t*)filter->args;

    if(args->size < args->window)
    {
        args->data[args->index] = raw;      // 添加记录
        args->size ++;
    }
    else
    {
        args->sum -= args->data[args->index];   // 减掉最旧
        args->data[args->index] = raw;          // 覆盖
    }
    args->sum += raw;
    args->index = (args->index + 1) % args->window;     // 移动index

    return args->sum / args->size;
}

void filter_init(filter_t *filter)
{
    pfm_ensure_ret_void(FILTER_IS_VALID(filter));

    if(g_filter_ops_table[filter->type].init)
        g_filter_ops_table[filter->type].init(filter);
}

void filter_deinit(filter_t *filter)
{
    pfm_ensure_ret_void(FILTER_IS_VALID(filter));

    if(g_filter_ops_table[filter->type].deinit)
        g_filter_ops_table[filter->type].deinit(filter);
}

extern double filter_filtering(filter_t *filter, double raw)
{
    pfm_ensure_ret(FILTER_IS_VALID(filter) && g_filter_ops_table[filter->type].filter, ERR_BAD_PARAM);

    return g_filter_ops_table[filter->type].filter(filter, raw);
}
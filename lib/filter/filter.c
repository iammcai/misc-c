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
#include "sort/sort.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// 检查filter合法
#define FILTER_IS_VALID(f)  \
    ((f) && ((f)->type < FILTER_TYPE_COUNT) && ((f)->type >= 0) && (f)->args)   \

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 滤波器操作集合定义
typedef struct{
    void (*init)(filter_t *filter);     // 初始化
    void (*deinit)(filter_t *filter);   // 析构
    error_code_e (*filter)(filter_t *filter, double raw, double *res);    // 滤波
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
 * @param[out]  res     - result
 * 
 * @retval      滤波输出
 * 
 * @note        应用均值滤波
 */
static error_code_e _filter_mean_filter(filter_t *filter, double raw, double *res);

/**
 * @brief       init median filter
 * 
 * @param[in]   filter
 * 
 * @note        初始化中值滤波器，申请数组内存
 */
static attr_force_inline void _filter_median_init(filter_t *filter);

/**
 * @brief       deinit median filter
 * 
 * @param[in]   filter
 * 
 * @note        销毁中值滤波器，释放数组内存
 */
static attr_force_inline void _filter_median_deinit(filter_t *filter);

/**
 * @brief       filter by median filter
 * 
 * @param[in]   filter
 * @param[in]   raw     - 原始值
 * @param[out]  res     - result
 * 
 * @retval      滤波输出
 * 
 * @note        应用中值滤波
 */
static error_code_e _filter_median_filter(filter_t *filter, double raw, double *res);

/**
 * @brief       filter by amplitude limit filter
 * 
 * @param[in]   filter
 * @param[in]   raw     - 原始值
 * @param[out]  res     - result
 * 
 * @retval      滤波输出
 * 
 * @note        应用限幅滤波
 */
static error_code_e _filter_amplitude_limit_filter(filter_t *filter, double raw, double *res);

/**
 * @brief       filter by low pass filter
 * 
 * @param[in]   filter
 * @param[in]   raw     - 原始值
 * @param[out]  res     - result
 * 
 * @retval      滤波输出
 * 
 * @note        应用一阶低通滤波
 */
static error_code_e _filter_low_pass_filter(filter_t *filter, double raw, double *res);

/**
 * @brief       filter by low pass filter
 * 
 * @param[in]   filter
 * @param[in]   raw     - 原始值
 * @param[out]  res     - result
 * 
 * @retval      滤波输出
 * 
 * @note        应用卡尔曼滤波
 */
static error_code_e _filter_kalman_filter(filter_t *filter, double raw, double *res);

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
    [FILTER_TYPE_MEDIAN] = {
        .init = _filter_median_init,
        .deinit = _filter_median_deinit,
        .filter = _filter_median_filter,
    },
    [FILTER_TYPE_AMPLITUDE_LIMIT] = {
        .init = NULL,
        .deinit = NULL,
        .filter = _filter_amplitude_limit_filter,
    },
    [FILTER_TYPE_LOW_PASS] = {
        .init = NULL,
        .deinit = NULL,
        .filter = _filter_low_pass_filter,
    },
    [FILTER_TYPE_KALMAN] = {
        .init = NULL,
        .deinit = NULL,
        .filter = _filter_kalman_filter,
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
    if(!args->data)
        args->data = mp_calloc(args->window, sizeof(double));
    pfm_ensure_ret_void(args->data);
}

static inline void _filter_mean_deinit(filter_t *filter)
{
    filter_mean_args_t *args = (filter_mean_args_t*)filter->args;

    // 释放数组内存
    mp_free(args->data, sizeof(double) * args->window);
    args->data = NULL;
}

static error_code_e _filter_mean_filter(filter_t *filter, double raw, double *res)
{
    pfm_ensure_ret(FILTER_IS_VALID(filter) && res, ERR_BAD_PARAM);

    // TODO: 消除累计误差
    filter_mean_args_t *args = (filter_mean_args_t*)filter->args;
    pfm_ensure_ret(args->data, ERR_BAD_PARAM);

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

    *res = args->sum / args->size;

    return ERR_NO_ERROR;
}

static inline void _filter_median_init(filter_t *filter)
{
    filter_median_args_t *args = (filter_median_args_t*)filter->args;
    // 修正window
    if(args->window == 0)   args->window = FILTER_MEDIAN_WINDOW_DEFAULT;
    // 申请数组内存
    if(!args->data)
        args->data = mp_calloc(args->window * 2, sizeof(double));
    pfm_ensure_ret_void(args->data);
    // 临时数组指向
    args->temp_data = args->data + args->window;
}

static inline void _filter_median_deinit(filter_t *filter)
{
    filter_median_args_t *args = (filter_median_args_t*)filter->args;

    // 释放数组内存
    mp_free(args->data, sizeof(double) * args->window * 2);
    args->data = NULL;
}

static error_code_e _filter_median_filter(filter_t *filter, double raw, double *res)
{
    pfm_ensure_ret(FILTER_IS_VALID(filter) && res, ERR_BAD_PARAM);

    filter_median_args_t *args = (filter_median_args_t*)filter->args;
    pfm_ensure_ret(args->data && args->temp_data, ERR_BAD_PARAM);

    if(args->size < args->window)       // 未满一个窗口
        args->size ++;
    args->data[args->index] = raw;      // 覆盖旧值
    args->index = (args->index + 1) % args->window;     // 更新index

    // raw data array复制进行排序
    memcpy(args->temp_data, args->data, sizeof(double) * args->size);
    sort_by_insert(args->temp_data, args->size, sizeof(double), _cmp_double);

    if((args->size % 2) == 1)
        *res = args->temp_data[args->size / 2];
    else
        *res = (args->temp_data[args->size / 2 - 1] + args->temp_data[args->size / 2]) / 2.0;

    return ERR_NO_ERROR;
}

static error_code_e _filter_amplitude_limit_filter(filter_t *filter, double raw, double *res)
{
    pfm_ensure_ret(FILTER_IS_VALID(filter) && res, ERR_BAD_PARAM);

    filter_amplitude_limit_args_t *args = (filter_amplitude_limit_args_t*)filter->args;

    if(args->first_filter)  // 首次滤波，不拦截
    {
        *res = raw;
        args->first_filter = 0;
        args->last_output = raw;
        args->reject_count = 0;
    }
    else
    {
        double delta = raw - args->last_output;
        delta = delta < 0 ? -delta : delta;
        if(delta > args->threshold)         // 超出阈值
        {
            args->reject_count ++;
            if(args->reject_count > args->reject_max)   // 超出最大拒绝次数，认为合法跳变
            {
                *res = raw;
                args->last_output = raw;
                args->reject_count = 0;
            }
            else    // 否则拒绝
                *res = args->last_output;
        }
        else        // 未超出阈值
        {
            *res = raw;
            args->last_output = raw;
            args->reject_count = 0;
        }
    }

    return ERR_NO_ERROR;
}

static error_code_e _filter_low_pass_filter(filter_t *filter, double raw, double *res)
{
    pfm_ensure_ret(FILTER_IS_VALID(filter) && res, ERR_BAD_PARAM);

    filter_low_pass_args_t *args = (filter_low_pass_args_t*)filter->args;
    
    // 检查alpha合法，进行钳制
    if(unlikely(args->alpha <= 0))
    {
        dbg_error("alpha %f invalid, set to %f", args->alpha, FILTER_LOW_PASS_ALPHA_DEFAULT);
        args->alpha = FILTER_LOW_PASS_ALPHA_DEFAULT;
    }
    else if(unlikely(args->alpha > 1))
    {
        dbg_error("alpha %f invalid, set to 1", args->alpha);
        args->alpha = 1;
    }

    if(args->first_filter)      // 首次滤波直通
    {
        args->first_filter = 0;
        args->last_output = raw;
    }
    else
        args->last_output = raw * args->alpha + args->last_output * (1 - args->alpha);

    *res = args->last_output;

    return ERR_NO_ERROR;
}

static error_code_e _filter_kalman_filter(filter_t *filter, double raw, double *res)
{
    pfm_ensure_ret(FILTER_IS_VALID(filter) && res, ERR_BAD_PARAM);

    filter_kalman_args_t *args = (filter_kalman_args_t*)filter->args;

    if(unlikely(args->Q < 0))
    {
        dbg_error("Q %f invalid, set to %f", args->Q, FILTER_KALMAN_Q_DEFAULT);
        args->Q = FILTER_KALMAN_Q_DEFAULT;
    }
    if(unlikely(args->R <= 0))
    {
        dbg_error("R %f invalid, set to %f", args->R, FILTER_KALMAN_R_DEFAULT);
        args->R = FILTER_KALMAN_R_DEFAULT;
    }

    if(unlikely(args->first_filter))
    {
        args->first_filter = 0;
        args->x = raw;
        args->P = args->R;
    }
    else
    {
        // 预测值
        double P_pred = args->P + args->Q;
        // 更新值
        double K = P_pred / (P_pred + args->R);
        args->x = args->x + K * (raw - args->x);
        args->P = (1.0 - K) * P_pred;
    }

    *res = args->x;

    return ERR_NO_ERROR;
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

extern error_code_e filter_filtering(filter_t *filter, double raw, double *res)
{
    pfm_ensure_ret(FILTER_IS_VALID(filter) && g_filter_ops_table[filter->type].filter, ERR_BAD_PARAM);

    return g_filter_ops_table[filter->type].filter(filter, raw, res);
}
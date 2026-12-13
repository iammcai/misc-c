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
#include <stdint.h>

#include "plat/compiler.h"
#include "plat/error.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

//

// 均值滤波窗口默认值
#define FILTER_MEAN_WINDOW_DEFAULT      (4)

// 中值滤波窗口默认值
#define FILTER_MEDIAN_WINDOW_DEFAULT    (5)

// 限幅滤波最大拒绝次数默认
#define FILTER_AMPLITUDE_LIMIT_REJECT_MAX_DEFAULT   (3)

// 一阶低通alpha默认值
#define FILTER_LOW_PASS_ALPHA_DEFAULT   (0.2)

// 卡尔曼默认Q
#define FILTER_KALMAN_Q_DEFAULT     (0.0025)
// 卡尔曼默认R
#define FILTER_KALMAN_R_DEFAULT     (0.0025)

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
 * 声明中值滤波器，外部用
 */
#define declare_filter_median(name, _window)    \
static filter_median_args_t filter_median_args_ ## name = { \
    .window = _window,  \
    .size = 0,  \
    .data = NULL,   \
    .index = 0, \
    .temp_data = NULL,  \
};  \
_declare_filter(name, FILTER_TYPE_MEDIAN, &filter_median_args_ ## name) \

/**
 * 声明限幅滤波器，外部用
 */
#define declare_filter_amplitude_limit(name, _threshold, _reject_max)   \
static filter_amplitude_limit_args_t filter_amplitude_limit_args_ ## name = { \
    .threshold = _threshold,    \
    .reject_count = 0,  \
    .reject_max = _reject_max == 0 ? FILTER_AMPLITUDE_LIMIT_REJECT_MAX_DEFAULT : _reject_max,   \
    .last_output = 0,   \
    .first_filter = 1,  \
};  \
_declare_filter(name, FILTER_TYPE_AMPLITUDE_LIMIT, &filter_amplitude_limit_args_ ## name)   \

/**
 * 声明一阶低通滤波器，外部用
 */
#define declare_filter_low_pass(name, _alpha)   \
static filter_low_pass_args_t filter_low_pass_args_ ## name = { \
    .alpha = _alpha,    \
    .last_output = 0,   \
    .first_filter = 1,  \
};  \
_declare_filter(name, FILTER_TYPE_LOW_PASS, &filter_low_pass_args_ ## name) \

/**
 * 声明卡尔曼滤波器，外部用
 */
#define declare_filter_kalman(name, _Q, _R)     \
static filter_kalman_args_t filter_kalman_args_ ## name = { \
    .x = 0, \
    .P = 0, \
    .Q = _Q,    \
    .R = _R,    \
    .first_filter = 1,  \
};  \
_declare_filter(name, FILTER_TYPE_KALMAN, &filter_kalman_args_ ## name) \

/**
 * 滤波，外部用
 */
#define filter_filter(name, raw, res)   \
    filter_filtering(&filter ## name, raw, &res)   \

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 滤波类型枚举
typedef enum{
    FILTER_TYPE_MEAN = 0,           // 均值滤波
    FILTER_TYPE_MEDIAN,             // 中值滤波
    FILTER_TYPE_AMPLITUDE_LIMIT,    // 限幅滤波
    FILTER_TYPE_LOW_PASS,           // 一阶低通
    FILTER_TYPE_KALMAN,             // 卡尔曼滤波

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

// 中值滤波参数
typedef struct{
    size_t window;          // 窗口长度
    size_t size;            // 有效数据长度
    double *data;           // 数据数组
    size_t index;           // 当前索引
    double *temp_data;      // 临时数组
}filter_median_args_t;

// 限幅滤波参数
typedef struct{
    double threshold;       // 变化阈值
    size_t reject_count;    // 连续拒绝次数
    size_t reject_max;      // 最大允许拒绝次数
    double last_output;     // 上次合法输出
    uint8_t first_filter;   // 首次滤波标记
}filter_amplitude_limit_args_t;

// 一阶低通滤波参数
typedef struct{
    double alpha;           // 平滑系数
    double last_output;     // 上次输出
    uint8_t first_filter;   // 首次滤波标记
}filter_low_pass_args_t;

// 卡尔曼滤波参数
typedef struct{
    double x;       // 状态估计。估计值，上次输出
    double P;       // 估计方差。不确定度
    double Q;       // 过程噪声方差。模型有多不准
    double R;       // 观测噪声方差。传感器有多吵
    uint8_t first_filter;   // 首次滤波标记
}filter_kalman_args_t;

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//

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
 * @param[out]  res     - result
 * 
 * @retval      errorcode
 */
extern error_code_e filter_filtering(filter_t *filter, double raw, double *res);

#endif
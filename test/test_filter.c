/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    test_filter.c
 * @brief   滤波器测试
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-12-09
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-12-09 | cai | Initial creation.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include "test.h"
#include "filter/filter.h"
#include "dbuf/dbuf.h"
#include "cli/cli.h"
#define DEBUG_MOD_ID_SET    (DEBUG_MOD_TEST)
#include "plat/debug.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

//

declare_filter_mean(test_mean, 5)
declare_filter_median(test_median, 6)
declare_filter_amplitude_limit(test_amplitude_limit, 2.5, 3)
declare_filter_low_pass(test_low_pass, 0.2)
declare_filter_kalman(test_kalman, 0.0025, 0.00125)

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// 滤波器输入
static const double input[] = {
    /* idx  0-15 | 阶段1：25°C 稳定，±0.1°C 噪声 */
    25.03, 24.97, 25.05, 24.95, 25.01, 24.99, 25.04, 24.96,
    25.02, 24.98, 25.06, 24.94, 25.00, 25.03, 24.97, 25.01,

    /* idx 16     | 阶段2：单点正毛刺 +10.2°C（应被限幅拒绝） */
    35.20,

    /* idx 17-18  | 阶段3：恢复 */
    25.02, 24.98,

    /* idx 19     | 阶段4：单点负毛刺 -10.2°C（应被限幅拒绝） */
    14.80,

    /* idx 20-21  | 阶段5：恢复 */
    25.01, 25.03,

    /* idx 22-35  | 阶段6：斜坡升温 25→28，每步 +0.2（< 阈值 1.0，限幅直通） */
    25.20, 25.40, 25.60, 25.80, 26.00, 26.20, 26.40, 26.60,
    26.80, 27.00, 27.20, 27.40, 27.60, 27.80,

    /* idx 36-40  | 阶段7：28°C 稳定 */
    28.02, 27.98, 28.01, 27.99, 28.00,

    /* idx 41-43  | 阶段8：连续 3 个同向毛刺（reject_max=3 时恰好全部剔除，不逃逸） */
    38.50, 39.20, 40.10,

    /* idx 44-45  | 阶段9：恢复 */
    28.01, 27.99,

    /* idx 46     | 阶段10：单步阶跃 -10°C（限幅需第 4 次采样才逃逸） */
    18.00,

    /* idx 47-51  | 阶段10续：18°C 保持（供限幅完成拒绝计数 → 逃逸） */
    18.02, 17.98, 18.01, 17.99, 18.00,

    /* idx 52-59  | 阶段11：18°C 稳定 + 噪声 */
    18.03, 17.97, 18.05, 17.95, 18.01, 17.99, 18.02, 17.98,
};

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

int test_filter()
{
    dbuf_t buf;
    double amp_lmt, mean, median, low_pass, kalman;

    dbuf_init(&buf);

    dbuf_append_snprintf(&buf, "%-16s%-16s%-16s%-16s%-16s%-16s\n", 
        "raw", "mean", "median", "amp_lmt", "low_pass", "kalman");
    dbuf_append_snprintf(&buf, "%-16s%-16s%-16s%-16s%-16s%-16s\n", 
        "---", "----", "------", "-------", "--------", "------");

    for(int i = 0; i < array_size(input); ++ i)
    {
        filter_filter(test_mean, input[i], mean);
        filter_filter(test_median, input[i], median);
        filter_filter(test_amplitude_limit, input[i], amp_lmt);
        filter_filter(test_low_pass, input[i], low_pass);
        filter_filter(test_kalman, input[i], kalman);
        dbuf_append_snprintf(&buf, "%-16.2f%-16.2f%-16.2f%-16.2f%-16.2f%-16.2f\n", 
            input[i], mean, median, amp_lmt, low_pass, kalman);
    }
    
    safe_printf("%s", dbuf_get_buffer(&buf));

    dbuf_destroy(&buf);

    return 0;
}
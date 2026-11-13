/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    debug.c
 * @brief   调试实现
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-06-09
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-06-09 | cai | Initial creation.
 *   1.1 | 2026-11-13 | cai | Add module debug control.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>

#include "plat/debug.h"
#include "plat/atom.h"
#include "event/ev_lock.h"
#include "cli/cli.h"
#include "proc/proc.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// dbg最大长度
#define DBG_LEN_MAX     (256)

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// debug module mask
static debug_level_e g_debug_module_level[DEBUG_MOD_CNT] = {};
// lock
static ev_rwlock_t g_debug_module_level_rwlock = EV_RWLOCK_INITIALIZER;

// 全局互斥锁，所有打印都需要
ev_mutex_t g_printf_mtx = EV_MUTEX_INITIALIZER;

// level - name 对照表
const char *level_name_table[debug_level_cnt] = {
    "none",
    "normal",
    "major",
    "error",
    "always",
    "all"
};

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

//

void _debug_printf(
    debug_mod_id_e modid,
    debug_level_e level,
    const char *file,
    const char *func,
    int line,
    const char *usr_fmt,
    ...
)
{
    if(unlikely(level >= debug_level_cnt))
        return;

    debug_level_e cur_level;
    ev_with_rdlock(&g_debug_module_level_rwlock)
        cur_level = g_debug_module_level[modid];

    // 决定是否打印
    int exit = 0;
    if(level == debug_level_always)                 // 指定alz时一定打印
        exit = 0;
    else if(cur_level == debug_level_all)           // 模式all时一定打印
        exit = 0;
    else if(cur_level == debug_level_none)          // 模式为none，不打印
        exit = 1;
    else if(cur_level != level)                     // 等级不匹配，不打印
        exit = 1;
    if(exit)
        return;

    va_list list;
    char dbg_fmt[DBG_LEN_MAX] = {};
    char name[16];      // prctl设置的名字最长15
    prctl(PR_GET_NAME, name);

    const char *fmt = NULL;
    switch(level)
    {
        case debug_level_normal:
            fmt = "[%.3f] [%s] [%s:%d %s] [%s/%d] %s\n";    // [time] [level] [file:line func] [P_NAME/PID] usr_fmt
            break;
        case debug_level_error:
            fmt = "[%.3f] [%s] [%s:%d %s] [%s/%d] " fmt_color_yellow "%s\n" fmt_color_clear;
            break;
        case debug_level_major:
            fmt = "[%.3f] [%s] [%s:%d %s] [%s/%d] " fmt_color_red "%s\n" fmt_color_clear;
            break;
        case debug_level_always:
            fmt = "[%.3f] [%s] [%s:%d %s] [%s/%d] " fmt_color_green "%s\n" fmt_color_clear;
            break;
        default:
            return;
    }

    // 获取时间
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC_RAW, &ts);

    va_start(list, usr_fmt);
    snprintf(dbg_fmt, DBG_LEN_MAX, fmt, 
        (double)ts.tv_sec + (double)ts.tv_nsec/1000000000, 
        level_name_table[level], file, line, func, name, proc_id_get(), usr_fmt
    );
    ev_with_mutex(&g_printf_mtx)
        vprintf(dbg_fmt, list);     // 输出

    va_end(list);
}

void _safe_printf(const char *fmt, ...)
{
    va_list list;
    va_start(list, fmt);
    ev_with_mutex(&g_printf_mtx)
        vprintf(fmt, list);     // 输出

    va_end(list);
}
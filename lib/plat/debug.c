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
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>

#include "plat/debug.h"
#include "plat/atom.h"
#include "event/ev_lock.h"
#include "proc/proc.h"
#include "dbuf/dbuf.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// dbg最大长度
#define DBG_LEN_MAX     (256)

// 打印格式 index name level 
#define DBG_LEVEL_DUMP_HEAD_FMT         "%-8s%-16s%-16s\n"
// 打印数据格式
#define DBG_LEVEL_DUMP_DATA_FMT         "%-8d%-16s%-16s\n"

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
static const char *g_level_name_table[debug_level_cnt] = {
    "none",
    "normal",
    "major",
    "error",
    "always",
    "all"
};

// 模块名字，数组idx对应debug_mod_id_e
static const char* g_debug_mod_id_name_table[] = {
    "all",
    "core", "proc_hb", "rpc", "uds", "uss", "shm", "filter", "sort", "fsm",
    "mp", "mp_fixed", "mp_nonfixed", "mp_slab",
    "ev_timer", "ev_loop", "ev_thd", "thp", "swdg", "fifo", "json", "dbuf",
    "cli", "httpd", "syslog",
    "net", "zcap", "ftx", "arp", "tcp", "ping", "tftp", "cmcp",
    "led", "sht30", "ssd1306", "bh1750", "sysmon",
    "test_proc", "test"
};
static_assert(DEBUG_MOD_CNT == array_size(g_debug_mod_id_name_table), 
    "array size of g_debug_mod_id_name_table must be DEBUG_MOD_CNT");

// debug level set 参数
cli_param_t debug_level_set_param[] = {
    {.required = 1, .type = PARAM_POS, .help = "module id: details in debug_mod_id_e"},
    {.required = 1, .type = PARAM_POS, .help = "debug level: none / all / normal / major"},
    {},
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
        g_level_name_table[level], file, line, func, name, proc_id_get(), usr_fmt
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

void debug_level_set_cli_hook(cli_ctx_t *ctx, unsigned char argc, char *argv[])
{
    dbuf_t dbuf;
    dbuf_init(&dbuf);

    // 提取modid和level
    if(argc != 2)
    {
        dbuf_append_snprintf(&dbuf, "-cli: Invalid Param.\n");
        goto done;
    }
    int modid = cli_param_parse_str_2_u32(argv[0]);
    if(modid < DEBUG_MOD_CORE || modid >= DEBUG_MOD_CNT)
    {
        dbuf_append_snprintf(&dbuf, "-debug: Error modid: %d.\n", modid);
        goto done;
    }
    debug_level_e level;
    if(!strcasecmp(argv[1], "all"))
        level = debug_level_all;
    else if(!strcasecmp(argv[1], "none"))
        level = debug_level_none;
    else if(!strcasecmp(argv[1], "normal"))
        level = debug_level_normal;
    else if(!strcasecmp(argv[1], "major"))
        level = debug_level_major;
    else
    {
        dbuf_append_snprintf(&dbuf, "-debug: Error level: %s.\n", argv[1]);
        goto done;
    }

    ev_with_wrlock(&g_debug_module_level_rwlock)
        g_debug_module_level[modid] = level;

done:
    dbuf_terminate(&dbuf);
    cli_printf(ctx, "%s", dbuf_get_buffer(&dbuf));
    dbuf_destroy(&dbuf);
}

void debug_level_show_cli_hook(cli_ctx_t *ctx, unsigned char argc, char *argv[])
{
    debug_level_e copy[DEBUG_MOD_CNT] = {};
    dbuf_t dbuf;
    dbuf_init(&dbuf);

    ev_with_rdlock(&g_debug_module_level_rwlock)
        memcpy(copy, g_debug_module_level, sizeof(debug_level_e) * DEBUG_MOD_CNT);

    dbuf_append_snprintf(&dbuf, "\n" DBG_LEVEL_DUMP_HEAD_FMT DBG_LEVEL_DUMP_HEAD_FMT,
        "index", "module_name", "debug_level",
        "-----", "-----------", "-----------");
    for(int i = 0; i < DEBUG_MOD_CNT; ++ i)
        dbuf_append_snprintf(&dbuf, DBG_LEVEL_DUMP_DATA_FMT, i, g_debug_mod_id_name_table[i], g_level_name_table[copy[i]]);

    dbuf_terminate(&dbuf);

    cli_printf(ctx, "%s\n", dbuf_get_buffer(&dbuf));

    dbuf_destroy(&dbuf);
}
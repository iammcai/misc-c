/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    debug.h
 * @brief   调试文件
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-06-09
 * @version 1.0
 *
 * @note    include "plat/debug.h"前需要定义DEBUG_MOD_ID_SET
 *
 * @history
 *   1.0 | 2026-06-09 | cai | Initial creation.
 *   1.1 | 2026-11-13 | cai | Add module debug control.
 */

#ifndef __DEBUG_H__
#define __DEBUG_H__

 /* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include "plat/compiler.h"
#include "cli/cli.h"

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 调试等级枚举
typedef enum{
    debug_level_none = 0,       // 不打印
    debug_level_normal,         // 普通等级
    debug_level_major,          // 关键信息
    debug_level_error,          // 错误信息
    debug_level_always,         // 永远打印的信息
    debug_level_all,            // 输出所有信息

    debug_level_cnt,
}debug_level_e;

// debug模块id，偏移量
typedef enum{
    DEBUG_MOD_ALL= 0,           // 所有模块

    DEBUG_MOD_CORE,             // core
    DEBUG_MOD_PROC_HB,          // process heartbeat
    DEBUG_MOD_RPC,              // rpc
    DEBUG_MOD_UDS,              // unix dgram socket
    DEBUG_MOD_USS,              // unix stream socket
    DEBUG_MOD_SHM,              // share memory
    DEBUG_MOD_FILTER,           // filter
    DEBUG_MOD_SORT,             // sort
    DEBUG_MOD_FSM,              // finite state machine

    DEBUG_MOD_MP,               // mp
    DEBUG_MOD_MPFIXED,          // mp fixed
    DEBUG_MOD_MPNONFXIED,       // mp nonfixed
    DEBUG_MOD_MPSLAB,           // mp slab

    DEBUG_MOD_EVTIMER,          // ev timer
    DEBUG_MOD_EVLOOP,           // ev loop
    DEBUG_MOD_EVTHD,            // ev thread
    DEBUG_MOD_THP,              // thread pool
    DEBUG_MOD_SWDG,             // sw wtd
    DEBUG_MOD_FIFO,             // first in first out
    DEBUG_MOD_JSON,             // json util
    DEBUG_MOD_DBUF,             // dynamic buffer

    DEBUG_MOD_CLI,              // cli
    DEBUG_MOD_HTTPD,            // httpd/web
    DEBUG_MOD_SYSLOG,           // syslog

    DEBUG_MOD_NET,              // net
    DEBUG_MOD_ZCAP,             // zcap
    DEBUG_MOD_FTX,              // ftx
    DEBUG_MOD_ARP,              // arp
    DEBUG_MOD_TCP,              // tcp
    DEBUG_MOD_PING,             // ping
    DEBUG_MOD_TFTP,             // tftp
    DEBUG_MOD_CMCP,             // cmcp

    DEBUG_MOD_LED,              // led
    DEBUG_MOD_SHT30,            // sht30
    DEBUG_MOD_SSD1306,          // ssd1306
    DEBUG_MOD_BH1750,           // bh1750
    DEBUG_MOD_SYSMON,           // sys mon

    DEBUG_MOD_TESTPROC,         // test process
    DEBUG_MOD_TEST,             // test

    DEBUG_MOD_CNT,              // count
}debug_mod_id_e;

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// 格式化输出控制
#define fmt_color_red           "\033[31m"
#define fmt_color_green         "\033[32m"
#define fmt_color_yellow        "\033[33m"
#define fmt_color_cyan          "\033[1;36m"
#define fmt_color_clear         "\033[0m"

/**
 * 外部使用，区分调试等级
 */
#define dbg(fmt, args...)   \
    _debug_printf(DEBUG_MOD_ID_SET, debug_level_normal, __FILE_NAME__, __func__, __LINE__, fmt, ##args);   \
/* dbg end */

#define dbg_major(fmt, args...) \
    _debug_printf(DEBUG_MOD_ID_SET, debug_level_major, __FILE_NAME__, __func__, __LINE__, fmt, ##args);   \
/* dbg_major end */

#define dbg_error(fmt, args...)     \
    _debug_printf(DEBUG_MOD_ID_SET, debug_level_error, __FILE_NAME__, __func__, __LINE__, fmt, ##args);   \
/* dbg_error end */

#define dbg_always(fmt, args...)    \
    _debug_printf(DEBUG_MOD_ID_SET, debug_level_always, __FILE_NAME__, __func__, __LINE__, fmt, ##args);   \
/* dbg_always end */

#define dbg_func_in()   \
    dbg_always("<<<=== FUNCTION IN");   \
/* dbg_func_in end */

/**
 * 外部使用，安全打印
 */
#define safe_printf(fmt, args...)   \
    _safe_printf(fmt, ##args)

/**
 * 外部使用，带调试的运行宏
 */
// 检查cond，不成立则dbg_err
#define pfm_ensure_dbg(cond) do{    \
    if(!(cond)) {   \
        dbg_error("cond %s check fail", #cond); \
    }   \
}while(0);  \
/* pfm_ensure_dbg end */
// 检查cond，不成立则返回ret
#define pfm_ensure_ret(cond, ret)   do{ \
    if(!(cond)) {   \
        dbg_error("cond %s check fail", #cond); \
        return ret; \
    }   \
}while(0);  \
/* pfm_ensure_ret end */
// 检查cond，不成立则返回，用于void类型
#define pfm_ensure_ret_void(cond)   do{ \
    if(!(cond)) {   \
        dbg_error("cond %s check fail", #cond); \
        return; \
    }   \
}while(0);  \
/* pfm_ensure_ret_void end */
// 检查cond，不成立则continue，用在循环中
#define pfm_ensure_continue(cond)   \
{ \
    if(!(cond)) {   \
        dbg_error("cond %s check fail", #cond); \
        continue;   \
    }   \
}   \
/* pfm_ensure_continue end */
// 检查cond，不成立则break，用在循环中
#define pfm_ensure_break(cond)  \
{ \
    if(!(cond)) {   \
        dbg_error("cond %s check fail", #cond); \
        break;  \
    }   \
}   \
/* pfm_ensure_break end */
// 检查cond，不成立则跳转到done
#define pfm_ensure_done(cond)   do{ \
    if(!(cond)) {   \
        dbg_error("cond %s check fail", #cond); \
        goto done;  \
    }   \
}while(0);  \
/* pfm_ensure_done end */
// 检查cond，不成立则手动修改返回值，跳转到done
#define pfm_ensure_ret_val_done(cond, ret, val) do{ \
    if(!(cond)) {   \
        dbg_error("cond %s check fail", #cond); \
        (ret) = (val);  \
        goto done;  \
    }   \
}while(0);  \
/* pfm_ensure_ret_val_done end */

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

/**
 * @brief       debug printf
 * 
 * @param[in]   modid   - module id
 * @param[in]   level   - debug level
 * @param[in]   file    - file name
 * @param[in]   func    - function name
 * @param[in]   line    - line number
 * @param[in]   usr_fmt - printf format
 * @param[in]   ...     - args
 * 
 */
extern void _debug_printf(
    debug_mod_id_e modid,
    debug_level_e level,
    const char *file,
    const char *func,
    int line,
    const char *usr_fmt,
    ...
);

/**
 * @brief       safe printf
 * 
 * @param[in]   fmt - format
 * @param[in]   ... - other args
 */
extern void _safe_printf(const char *fmt, ...);

/**
 * @brief       cli hook for debug level set
 */
extern void debug_level_set_cli_hook(cli_ctx_t *ctx, unsigned char argc, char *argv[]);

/**
 * @brief       cli hook for debug level show
 */
extern void debug_level_show_cli_hook(cli_ctx_t *ctx, unsigned char argc, char *argv[]);

#endif
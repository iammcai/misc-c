/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    cmcp.c
 * @brief   CMCP实现
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-09-02
 * @version 1.0
 *
 * @note    CMCP: Cai Misc-C Communicate Protocol，练习自定义协议实现
 *
 * @history
 *   1.0 | 2026-09-02 | cai | Initial creation.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <pthread.h>

#include "cmcp/cmcp.h"
#define DEBUG_MOD_ID_SET        (DEBUG_MOD_CMCP)
#include "plat/debug.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

extern void* _cmcp_fsm(void *args);
extern void cmcp_fsm_exit();

extern void cmcp_fsm_msg_push(cmcp_fsm_msg_t *msg);

extern void cmcp_pkt_init();
extern void cmcp_pkt_exit();

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// fsm tid
static pthread_t g_mcp_fsm_tid;

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

void cmcp_on_cli_hook(cli_ctx_t *ctx, unsigned char argc, char *argv[])
{
    cmcp_fsm_msg_t msg = {.event = CMCP_EVENT_START};
    cmcp_fsm_msg_push(&msg);
}

void cmcp_off_cli_hook(cli_ctx_t *ctx, unsigned char argc, char *argv[])
{
    cmcp_fsm_msg_t msg = {.event = CMCP_EVENT_ABORT};
    cmcp_fsm_msg_push(&msg);
}

void cmcp_module_init()
{
    // 初始化报文相关
    cmcp_pkt_init();

    // 创建状态机线程
    pthread_create(&g_mcp_fsm_tid, NULL, _cmcp_fsm, NULL);

    dbg_major("mcp module init ok");
}

void cmcp_module_exit()
{
    // 结束状态机线程
    cmcp_fsm_exit();
    pthread_join(g_mcp_fsm_tid, NULL);

    // 注销发包相关
    cmcp_pkt_exit();
}
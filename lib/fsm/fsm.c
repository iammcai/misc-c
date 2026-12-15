/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    fsm.c
 * @brief   有限状态机实现
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-12-14
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-12-14 | cai | Initial creation.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <pthread.h>
#include <sys/prctl.h>

#include "fsm/fsm.h"
#define DEBUG_MOD_ID_SET    (DEBUG_MOD_FSM)
#include "plat/debug.h"
#include "event/ev_timer.h"
#include "plat/atom.h"

#include "syslog/syslog_api.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

//

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 状态机类型定义
struct fsm_s{
    const char *desc;       // 状态机描述

    const fsm_state_entry_t *state_entry_tbl;   // 状态描述表
    size_t state_entry_count;                   // 状态描述表项数量
    const fsm_trans_entry_t *trans_entry_tbl;   // 状态切换表
    size_t trans_entry_count;                   // 状态切换表项数量
    
    fsm_state_t state;          // 当前状态
    struct timespec trans_ts;   // 当前状态切换时间戳

    void *user_data;            // 用户数据，上下文啥的

    ATOMIC_UINT8_T inited;      // 初始化标记，避免重复初始化
};

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//

/**
 * @brief       update fsm trans ts
 */
static attr_force_inline void _fsm_trans_ts_update(fsm_t *fsm)
{
    if(fsm)
        realtime_get_timestamp(&fsm->trans_ts);
}

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

error_code_e fsm_init(
    fsm_t *fsm, 
    const char *desc, 
    const fsm_state_entry_t *state_entry_tbl, 
    size_t state_entry_count, 
    const fsm_trans_entry_t *trans_entry_tbl,
    size_t trans_entry_count, 
    fsm_state_t initial_state,
    void *user_data
)
{
    pfm_ensure_ret(fsm && state_entry_tbl && state_entry_count &&
        (trans_entry_tbl || trans_entry_count == 0), ERR_BAD_PARAM);    // 允许不进行状态迁移
    pfm_ensure_ret(initial_state >= 0 && (size_t)initial_state < state_entry_count, ERR_BAD_PARAM);

    // 0 -> 1
    uint8_t flag = 0;
    if(!ATOM_CMP_XCHG_WEAK(&fsm->inited, &flag, 1, MORDER_ACQ_REL, MORDER_RELAXED))
        return ERR_FSM_INITED;

    fsm->desc = desc;

    fsm->state_entry_tbl = state_entry_tbl;
    fsm->state_entry_count = state_entry_count;
    fsm->trans_entry_tbl = trans_entry_tbl;
    fsm->trans_entry_count = trans_entry_count;

    fsm->state = initial_state;
    _fsm_trans_ts_update(fsm);

    fsm->user_data = user_data;

    // 执行初始状态enter
    if(fsm->state_entry_tbl[initial_state].enter)
        fsm->state_entry_tbl[initial_state].enter(fsm, NULL);

    return ERR_NO_ERROR;
}

bool fsm_dispatch(fsm_t *fsm, fsm_event_t event, void *event_data)
{
    pfm_ensure_ret(fsm && fsm->state >= 0 && (size_t)fsm->state < fsm->state_entry_count, false);

    dbg_always("fsm %s, current state %d:%s, event %d", 
        fsm->desc, fsm->state, fsm->state_entry_tbl[fsm->state].desc, event);

    // 查表，优先精准匹配
    const fsm_trans_entry_t *trans = NULL, *trans_ambiguous = NULL;
    fsm_state_t state_current = fsm->state;
    for(size_t i = 0; i < fsm->trans_entry_count; ++ i)
    {
        if(state_current == fsm->trans_entry_tbl[i].from && 
            event == fsm->trans_entry_tbl[i].event)     // 精确匹配
        {
            trans = &fsm->trans_entry_tbl[i];
            break;
        }
        else if(FSM_STATE_ANY == fsm->trans_entry_tbl[i].from &&
            event == fsm->trans_entry_tbl[i].event)     // 模糊匹配，任意状态+对应动作
        {
            trans_ambiguous = &fsm->trans_entry_tbl[i];
            continue;
        }
    }
    if(!trans)      // 没有精确匹配，那么退而求其次
        trans = trans_ambiguous;
    if(!trans)      // 还没有，那么是错误输入或者转换表有问题
        return false;

    // 判断状态是否更改
    if(trans->guard)
    {   
        bool guard = trans->guard(fsm, event_data);
        if(false == guard)
        {
            return false;
        }
    }

    // 判断状态是否切换
    fsm_state_t state_dest = trans->to;

    if(state_dest == FSM_STATE_NOCHANGE || state_dest == state_current)
        return false;

    pfm_ensure_ret(state_dest >= 0 && (size_t)state_dest < fsm->state_entry_count, false);

    // 状态切换，执行exit、action、enter
    if(fsm->state_entry_tbl[state_current].exit)
        fsm->state_entry_tbl[state_current].exit(fsm, event_data);
    if(trans->action)
        trans->action(fsm, event_data);
    fsm->state = state_dest;            // 执行enter前更新状态
    _fsm_trans_ts_update(fsm);
    if(fsm->state_entry_tbl[state_dest].enter)
        fsm->state_entry_tbl[state_dest].enter(fsm, event_data);

    dbg_always("fsm %s state change to %d:%s", fsm->desc, state_dest, fsm->state_entry_tbl[state_dest].desc);

    return true;
}
/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    fsm.h
 * @brief   有限状态机框架头文件
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-12-14
 * @version 1.0
 *
 * @note    没有做并发保护，调用方自行保证
 *
 * @history
 *   1.0 | 2026-12-14 | cai | Initial creation.
 */

#ifndef __FSM_H__
#define __FSM_H__

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "plat/compiler.h"
#include "plat/error.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

//

// 任意状态，用于原状态通配
#define FSM_STATE_ANY       (-1)
// 状态不切换
#define FSM_STATE_NOCHANGE  (-2)

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 状态
typedef int16_t fsm_state_t;
// 事件
typedef int16_t fsm_event_t;

// 状态机声明
typedef struct fsm_s fsm_t;

// 判断是否状态切换函数签名
typedef bool (*fsm_guard_func_t)(fsm_t *fsm, void *event_data);
// 执行动作的回调签名
typedef void (*fsm_action_func_t)(fsm_t *fsm, void *event_data);

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//

// 状态表项定义
typedef struct{
    const char *desc;               // 状态描述
    fsm_action_func_t enter;        // 状态进入回调
    fsm_action_func_t exit;         // 状态退出回调
}fsm_state_entry_t;

// 状态切换表项定义
typedef struct{
    fsm_state_t from;           // 原来的状态
    fsm_event_t event;          // 事件
    fsm_state_t to;             // 新状态
    fsm_guard_func_t guard;     // 判断是否状态切换，NULL表示无条件切换
    fsm_action_func_t action;   // 状态切换执行回调，时序位于exit和enter之间
}fsm_trans_entry_t;

/**
 * @brief       init fsm
 * 
 * @param[in]   fsm     - pointer to fsm
 * @param[in]   desc    - description for fsm
 * @param[in]   state_entry_tbl     - 状态表，下标必须和状态对应
 * @param[in]   state_entry_count   - 状态表大小
 * @param[in]   trans_entry_tbl     - 状态转换表
 * @param[in]   trans_entry_count   - 状态转换表大小
 * @param[in]   initial_state       - 初始状态
 * @param[in]   user_data           - 用户数据
 * 
 * @retval      error code
 */
extern error_code_e fsm_init(
    fsm_t *fsm, 
    const char *desc, 
    const fsm_state_entry_t *state_entry_tbl, 
    size_t state_entry_count, 
    const fsm_trans_entry_t *trans_entry_tbl,
    size_t trans_entry_count, 
    fsm_state_t initial_state,
    void *user_data
);

/**
 * @brief       dispatch event into fsm
 * 
 * @param[in]   fsm
 * @param[in]   event
 * @param[in]   event_data
 * 
 * @retval      true - 状态切换； false - 状态保持
 * 
 * @note        事件输入到fsm，外部自行保证并发
 */
extern bool fsm_dispatch(fsm_t *fsm, fsm_event_t event, void *event_data);

#endif
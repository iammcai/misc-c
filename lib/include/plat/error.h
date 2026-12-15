/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    error.h
 * @brief   错误码头文件
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-11-13
 * @version 1.0
 *
 * @note    从debug.h抽离
 *
 * @history
 *   1.0 | 2026-11-13 | cai | Initial creation.
 */

#ifndef __ERROR_H__
#define __ERROR_H__

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// 错误码枚举
typedef enum{
    ERR_NO_ERROR = 0,               // 无错误
    ERR_BAD_PARAM,                  // 参数错误
    ERR_NO_MEM,                     // 内存不足
    ERR_NOT_SUPPORT,                // 未支持
    ERR_SYS_API_ERROR,              // 系统API报错
    ERR_NO_DEV,                     // 设备不存在
    ERR_NO_OPER,                    // 实际无操作

    // rpc
    ERR_RPC_START = 100,            // rpc错误码起始
    ERR_RPC_SYNC_POOL_FULL,         // 同步调用池满
    ERR_RPC_SYNC_TIMEOUT,           // 同步调用超时
    ERR_RPC_SERVER_FUNC_NOT_EXIST,  // 服务函数不存在
    ERR_RPC_SYNC_CTX_ERROR,         // 同步调用上下文出错
    ERR_RPC_IN_PARAM_TLV_NOT_EXIST,     // rpc调用入参数中tlv不存在
    ERR_RPC_OUT_PARAM_TLV_NOT_EXIST,    // rpc调用出参数中tlv不存在

    // timer
    ERR_EV_TIMER_START = 200,       // 定时器错误码起始
    ERR_EV_TIMER_CREATE_FAIL,       // 定时器创建失败

    // fsm
    ERR_FSM_START = 300,            // fsm错误码起始
    ERR_FSM_INITED,                 // fsm已经初始化完毕

    // web模块，http模块
    ERR_WEB_START = 800,            // web错误码起始
    ERR_WEB_INIT_FAIL,              // 初始化失败
    ERR_WEB_HTTP_CGI_NOT_FOUND,     // cgi接口不存在
    ERR_WEB_HTTP_CGI_RESP_ERROR,    // 获取cgi响应失败

    // ftx模块
    ERR_FTX_START = 900,            // ftx错误码起始
    ERR_FTX_SOCKET_FAIL,            // socket操作错误
    ERR_FTX_IOCTL_FAIL,             // io ctl操作错误

    // nt模块
    ERR_NT_START = 1000,            // net tool错误码起始
    ERR_NT_SOCK_ERROR,              // socket出错
    ERR_NT_IF_ERROR,                // 接口错误
    ERR_NT_CIDR_INVALID,            // cidr地址错误
    ERR_NT_ARP_CACHE_NOT_EXIST,     // arp cache不存在
    ERR_NT_ARP_SEND_FAIL,           // 发送arp失败
    ERR_NT_PING_DMAC_UNKNOWN,       // ping目的mac未知
    ERR_NT_TFTP_FILE_FAIL,          // tftp打开文件失败

    // SHT30
    ERR_SHT30_START = 1200,         // sht30错误码开始
    ERR_SHT30_DEVICE_NOT_EXIST,     // sht30设备不存在
    ERR_SHT30_ATTR_NOT_EXIST,       // sht30属性不存在
    ERR_SHT30_HW_ERR,               // 硬件错误

    // json
    ERR_JSON_START = 1300,          // json错误码起始
    ERR_JSON_DEPTH_MAX,             // json嵌套深度超出
    ERR_JSON_END_WITHOUT_START,     // 没有start即调用end
    ERR_JSON_FRAME_TYPE_MISMATCH,   // frame匹配失败，比如{]

    // syslog
    ERR_SYSLOG_START = 1400,        // syslog错误码起始
    ERR_SYSLOG_BUFFER_NO_EXIST,     // syslog buffer不存在
    ERR_SYSLOG_BUFFER_WRITE_FAIL,   // syslog buffer写入失败
    ERR_SYSLOG_FLASH_FILE_NO_EXIST, // 日志flash文件不存在

}error_code_e;

#endif
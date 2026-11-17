/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    httpd_interval.h
 * @brief   httpd内部接口头文件
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-11-16
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-11-16 | cai | Initial creation.
 */

#ifndef __HTTPD_INTERNAL_H__
#define __HTTPD_INTERNAL_H__

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <fcntl.h>

#include "plat/compiler.h"
#include "dbuf/dbuf.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

/*
┌─────────────────────────────────────────────┐
│ GET / HTTP/1.1\r\n                          │  ← Request Line
├─────────────────────────────────────────────┤
│ Host: 169.254.85.188:9090\r\n               │
│ Connection: keep-alive\r\n                  │  ← Headers
│ ...                                         │
│ Accept-Language: zh-CN,zh;q=0.9\r\n         │
├─────────────────────────────────────────────┤
│ \r\n                                        │  ← Empty line (headers end)
├─────────────────────────────────────────────┤
│ (body if Content-Length > 0)                │  ← Body
└─────────────────────────────────────────────┘
*/

// http header定义
typedef struct{
#define HTTP_HEADER_NAME_MAX    (64)
    char name[HTTP_HEADER_NAME_MAX];
#define HTTP_HEADER_VALUE_MAX   (512)
    char value[HTTP_HEADER_VALUE_MAX];
}http_header_t;

// http request定义
typedef struct{
#define HTTP_METHOD_MAX         (16)
    char method[HTTP_METHOD_MAX];       // GET POST
#define HTTP_URI_MAX            (128)
    char uri[HTTP_URI_MAX];             // uri
#define HTTP_VERSION_MAX        (16)
    char version[HTTP_VERSION_MAX];     // HTTP/1.1

#define HTTP_HEADERS_COUNT_MAX  (64)
    http_header_t headers[HTTP_HEADERS_COUNT_MAX];      // 键值对
    int header_count;                   // headers有效长度

    const char *body;                   // body起始
    size_t body_len;                    // body长度
}http_request_t;

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//

/**
 * @brief       set fd nonblocking
 * 
 * @param[in]   fd
 * 
 * @retval      error code
 */
static attr_force_inline int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

/**
 * @brief       进行http解析
 * 
 * @param[in]   fd
 * @param[in]   buf     - 新的msg
 */
extern void _httpd_parse_msg(int fd, dbuf_t *buf);

/**
 * @brief       httpd parse处理连接关闭，释放相关资源
 * 
 * @param[in]   fd
 */
extern void _httpd_parse_connection_close(int fd);

/**
 * @brief       接收解析后的请求，进行分发决定响应内容
 * 
 * @param[in]   fd
 * @param[in]   req     - http request
 */
extern void _httpd_router_handle(int fd, http_request_t *req);

/**
 * @brief       init parser
 */
extern void _httpd_parser_init();

/**
 * @brief       deinit parser
 */
extern void _httpd_parser_deinit();

#endif
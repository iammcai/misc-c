/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    router.c
 * @brief   httpd router实现，sender也放在这里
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

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <string.h>
#include <stdlib.h>
#include <sys/errno.h>
#include <sys/stat.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/sendfile.h>       // for sendfile

#include "httpd/httpd_internal.h"
#define DEBUG_MOD_ID_SET    (DEBUG_MOD_HTTPD)
#include "plat/debug.h"
#include "json_util/json_util.h"
#include "event/ev_timer.h"
#include "led/led.h"
#include "sht30/sht30.h"
#include "sysmon/sysmon.h"
#include "zcap/zcap.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// http文件长度
#define HTTPD_PATH_MAX_LEN          (128)

// http文件资源前缀
#define HTTPD_RESOURCE_PREFIX       ("../mgnt/httpd/static")

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// http路由处理函数
typedef error_code_e (*http_route_cb_func_t)(json_builder_t *jb);

// cgi数据内容返回的函数签名
typedef error_code_e (*http_cgi_response_f)(json_builder_t *jb);

// cgi条目定义
typedef struct{
    const char *uri;
    http_cgi_response_f func;
}httpd_cgi_entry_t;

// 文件类型条目
typedef struct{
    const char *ext;        // 拓展名
    const char *type;       // 响应类型
}httpd_mime_entry_t;

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

static attr_force_inline const char* _httpd_router_get_mime_type(const char *path);

/**
 * @brief       读取文件进行发送
 * 
 * @param[in]   fd
 * @param[in]   uri
 */
static void _httpd_router_send_file(int fd, const char *uri);

/**
 * @brief       处理前端post请求，返回json格式数据
 * 
 * @param[in]   fd
 * @param[in]   uri
 */
static void _httpd_router_send_cgi(int fd, const char *uri);

/**
 * @brief       send http error response
 * 
 * @param[in]   fd      - fd
 * @param[in]   code    - error code
 * @param[in]   reason  - error reason
 */
static void _httpd_send_error_response(int fd, int code, const char *reason);

/**
 * @brief       get cgi response body
 * 
 * @param[in]   uri     - uri
 * @param[in]   jb      - json builder
 * 
 * @retval      error code
 */
static attr_pure_inline error_code_e _httpd_get_cgi_response(const char *uri, json_builder_t *jb);

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// cgi响应接口表项
static httpd_cgi_entry_t g_httpd_cgi_response_table[] = {
    // dashboard
    {"/api/sys/realtime",               sys_realtime_http_cgi_cb},
    // device
    {"/api/led/turn",                   led_turn_http_cgi_cb},
    {"/api/device/sync",                sysmon_device_sync_cgi_cb},
    {"/api/sht30/history",              sht30_history_http_cgi_cb},
    // network
    {"/api/network/sync",               zcap_network_sync_cgi_cb},
    {"/api/network/history",            zcap_network_history_cgi_cb},
    // system monitor
    {"/api/sysmon/sync",                sysmon_sync_http_cgi_cb},
};

// mime表项
static httpd_mime_entry_t g_http_mime_table[] = {
    {".html",   "text/html; charset=utf-8"},
    {".htm",    "text/html; charset=utf-8"},
    {".css",    "text/css; charset=utf-8"},
    {".js",     "application/javascript; charset=utf-8"},
    // TODO: 可扩展
};

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

static inline error_code_e _httpd_get_cgi_response(const char *uri, json_builder_t *jb)
{
    dbg_major("receive uri %s", uri);

    for(size_t i = 0; i < array_size(g_httpd_cgi_response_table); ++ i)
        if(0 == strcasecmp(g_httpd_cgi_response_table[i].uri, uri))
            if(g_httpd_cgi_response_table[i].func)
                return g_httpd_cgi_response_table[i].func(jb);
            else
                return ERR_WEB_HTTP_CGI_NOT_FOUND;
    return ERR_WEB_HTTP_CGI_NOT_FOUND;
}

static attr_force_inline const char* _httpd_router_get_mime_type(const char *path)
{
    const char *dot = strchr(path, '.');
    if(!dot)
        return "application/octet-stream";

    size_t count = array_size(g_http_mime_table);
    for(size_t i = 0; i < count; ++ i)
        if(strcasecmp(dot, g_http_mime_table[i].ext) == 0)
            return g_http_mime_table[i].type;

    return "application/octet-stream";
}

static void _httpd_router_send_file(int fd, const char *uri)
{
    /* =-=-=-=-=-=-=-=- 路径拼接校验 -=-=-=-=-=-=-=-= */

    char filepath[HTTPD_PATH_MAX_LEN] = {};
    // 检查是否"/"开头
    if(strncmp(uri, "/", 1) != 0)
        goto bad_request;

    // 拼接路径
    if(strlen(uri) == 1)
        snprintf(filepath, HTTPD_PATH_MAX_LEN, "%s/index.html", HTTPD_RESOURCE_PREFIX);
    else
        snprintf(filepath, HTTPD_PATH_MAX_LEN, "%s%s", HTTPD_RESOURCE_PREFIX, uri);
    // 检查真实路径在resource目录下
    char resolved[HTTPD_PATH_MAX_LEN] = {};
    if(NULL == realpath(filepath, resolved))
    {
        if(errno == ENOENT)
            goto not_found;
        goto forbidden;
    }
    char resolved_prefix[HTTPD_PATH_MAX_LEN] = {};
    if(NULL == realpath(HTTPD_RESOURCE_PREFIX, resolved_prefix))
        goto internal_error;
    if((strncmp(resolved, resolved_prefix, strlen(resolved_prefix)) != 0) ||
        (resolved[strlen(resolved_prefix)] != '/' && resolved[strlen(resolved_prefix)] != '\0'))
        goto forbidden;
    
    /* =-=-=-=-=-=-=-=- 获取文件信息 -=-=-=-=-=-=-=-= */

    // 检查文件能否打开
    struct stat st = {};
    if(stat(resolved, &st) < 0)
    {
        if(errno == ENOENT)
            goto not_found;
        goto forbidden;
    }
    // 检查确实是普通文件
    if(!S_ISREG(st.st_mode))
        goto forbidden;

    /* =-=-=-=-=-=-=-=- 打开文件并发送 -=-=-=-=-=-=-=-= */

    int file_fd = open(resolved, O_RDONLY);
    if(file_fd < 0)
        goto internal_error;

    const char *mime = _httpd_router_get_mime_type(resolved);
    dbuf_t dbuf;
    dbuf_init(&dbuf);
    dbuf_append_snprintf(&dbuf,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %ld\r\n"
        "Connection: keep-alive\r\n"
        "Server: TinyCServer/1.0\r\n"
        "\r\n",
        mime, (long)st.st_size);
    // 循环写，确保头部完整发出
    ssize_t written = 0;
    size_t hdr_len = dbuf_get_size(&dbuf);
    char *header_buf = dbuf_get_buffer(&dbuf);
    while(written < hdr_len)
    {
        ssize_t w = write(fd, header_buf + written, hdr_len - written);
        if(w <= 0)
        {
            dbg_error("write() header fail");
            close(file_fd);
            return;
        }
        written += w;
    }
    dbuf_destroy(&dbuf);

    // 发送文件本体
    off_t offset = 0;
    while(offset < st.st_size)
    {
        ssize_t send = sendfile(fd, file_fd, &offset, st.st_size - offset);
        if(send <= 0)
        {
            if(errno == EAGAIN || errno == EINTR)
                continue;
            dbg_error("sendfile() fail");
            close(file_fd);
            return;
        }
    }
    // 关闭文件
    close(file_fd);

    dbg_major("send file for uri %s ok", uri);

    return;

bad_request:
    _httpd_send_error_response(fd, 400, "Bad Request");
    return;
not_found:
    _httpd_send_error_response(fd, 404, "Not Found");
    return;
forbidden:
    _httpd_send_error_response(fd, 403, "Forbidden");
    return;
internal_error:
    _httpd_send_error_response(fd, 500, "Internal Server Error");
    return;
}

static void _httpd_router_send_cgi(int fd, const char *uri)
{
    json_builder_t *jb = json_create();
    dbuf_t dbuf;
    dbuf_init(&dbuf);

    /* =-=-=-=-=-=-=-=- 获取cgi响应体 -=-=-=-=-=-=-=-= */

    error_code_e ret = _httpd_get_cgi_response(uri, jb);
    if(ERR_NO_ERROR != ret)
        goto not_found;

    /* =-=-=-=-=-=-=-=- 组装响应 -=-=-=-=-=-=-=-= */
    dbuf_append_snprintf(&dbuf,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/json; charset=utf-8\r\n"
        "Content-Length: %ld\r\n"
        "Connection: keep-alive\r\n"
        "Cache-Control: no-cache\r\n"
        "\r\n"
        "%s",
        json_length_get(jb), json_string_get(jb));

    /* =-=-=-=-=-=-=-=- 发送 -=-=-=-=-=-=-=-= */

    ssize_t written = 0;
    size_t total = dbuf_get_size(&dbuf);
    char* buf = dbuf_get_buffer(&dbuf);
    while(written < total)
    {
        ssize_t w = write(fd, buf + written, total - written);
        if(w <= 0)
        {
            dbg_error("write() fail");
            return;
        }
        written += w;
    }

    json_destroy(jb);
    dbuf_destroy(&dbuf);

    dbg("httpd router response cgi done");

    return;

not_found:
    json_destroy(jb);
    dbuf_destroy(&dbuf);
    _httpd_send_error_response(fd, 404, "Not Found");
}

static void _httpd_send_error_response(int fd, int code, const char *reason)
{
    dbuf_t dbuf_body;
    dbuf_t dbuf_header;
    dbuf_init(&dbuf_body);
    dbuf_init(&dbuf_header);

    // body
    dbuf_append_snprintf(&dbuf_body,
        "<html><head><title>%d %s</title></head>"
        "<body><h1>%d %s</h1></body></html>",
        code, reason, code, reason);
    // header，其中包含body长度
    dbuf_append_snprintf(&dbuf_header,
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: text/html; charset=utf-8\r\n"
        "Content-Length: %d\r\n"
        "Connection: keep-alive\r\n"
        "\r\n",
        code, reason, dbuf_get_size(&dbuf_body));
    
    // header + body单独发送
    size_t remain = dbuf_get_size(&dbuf_header);
    size_t written = 0;
    char *buf = dbuf_get_buffer(&dbuf_header);
    while(remain)
    {
        ssize_t w = write(fd, buf + written, remain);
        if(w <= 0)
        {
            dbg_error("write fail");
            break;
        }
        remain -= w;
        written += w;
    }
    // body
    remain = dbuf_get_size(&dbuf_body);
    written = 0;
    buf = dbuf_get_buffer(&dbuf_body);
    while(remain)
    {
        ssize_t w = write(fd, buf + written, remain);
        if(w <= 0)
        {
            dbg_error("write fail");
            break;
        }
        remain -= w;
        written += w;
    }

    dbg("send error response for fd %d, code %d, reason %s", fd, code, reason);

    dbuf_destroy(&dbuf_body);
    dbuf_destroy(&dbuf_header);
}

void _httpd_router_handle(int fd, http_request_t *req)
{
    pfm_ensure_ret_void(fd >= 0 && req);

    dbg_major("Router handle -> method: %s, uri %s", req->method, req->uri);

    if(0 == strcasecmp(req->method, "GET"))     // get文件资源
        _httpd_router_send_file(fd, req->uri);
    else if(0 == strcasecmp(req->method, "POST"))       // 处理cgi
        _httpd_router_send_cgi(fd, req->uri);
    else
        _httpd_send_error_response(fd, 403, "Forbidden");       // 暂不支持别的method
}
/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    parser.c
 * @brief   httpd解析实现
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

#include "httpd/httpd_internal.h"
#include "type/type_hash.h"
#include "mp/mp.h"
#define DEBUG_MOD_ID_SET    (DEBUG_MOD_HTTPD)
#include "plat/debug.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 预定义hash用来存储httpd连接
pre_declare_hash(httpd_connection)

// httpd存储结构定义
typedef struct{
    int fd;         // socket conn fd, hash key
    dbuf_t buf;     // 消息缓存
    httpd_connection_hash_item_t item;      // hash item
}httpd_connection_t;

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//

/**
 * @brief       debug dump request
 */
static attr_force_inline void _httpd_parse_dump_request(http_request_t *req)
{
    dbuf_t dbuf;
    dbuf_init(&dbuf);

    dbuf_append_snprintf(&dbuf, "method: %s; uri: %s; version: %s\n\nheaders:\n", req->method, req->uri, req->version);
    for(int i = 0; i < req->header_count; ++ i)
        dbuf_append_snprintf(&dbuf, "%s: %s\n", req->headers[i].name, req->headers[i].value);

    dbuf_append_snprintf(&dbuf, "\nbody len: %d\n", req->body_len);
    if(req->body_len > 0)
        dbuf_append_snprintf(&dbuf, "%s\n", req->body);

    dbuf_terminate(&dbuf);
    dbg("%s", dbuf_get_buffer(&dbuf));
    dbuf_destroy(&dbuf);
}

/**
 * @brief       cmp func for hash
 */
static attr_pure_inline int _httpd_connection_cmp(httpd_connection_t *c1, httpd_connection_t *c2)
{
    return c1->fd - c2->fd;
}

static attr_pure_inline unsigned int _httpd_connection_hash(httpd_connection_t *c)
{
    return type_hash_jhash(&c->fd, sizeof(int), 0);
}

// 定义hash操作
declare_hash(httpd_connection, httpd_connection, httpd_connection_t, item, 1, 31, _httpd_connection_cmp, _httpd_connection_hash)

/**
 * @brief       从hashtable获取已有http连接管理变量，没有的话新建
 */
static httpd_connection_t* _httpd_connection_get_or_create(int fd);

/**
 * @brief       解析http缓冲区，可能粘包拆包
 * 
 * @param[in]   buf     - 缓冲区起始
 * @param[in]   buf_size    - 缓冲区长度
 * 
 * @retval      成功解析的长度
 * 
 * @note        尝试解析一个完整的报文，外部需要循环调用直到缓存不完整
 */
static size_t _httpd_parse_full(char *buf, size_t buf_size, http_request_t *req);

/**
 * @brief       在 data[0..len) 中查找 "\r\n"
 * 
 * @retval      >= 0: \r\n 的起始偏移, -1: 未找到
 */
static attr_force_inline int _httpd_parse_find_crlf(const char *data, size_t len)
{
    for(size_t i = 0; i + 1 < len; i++)
    {
        if(data[i] == '\r' && data[i+1] == '\n')
            return (int)i;
    }
    return -1;
}

/**
 * @brief       解析请求行，例如：GET /path HTTP/1.1
 * 
 * @param[in]   line
 * @param[in]   len     - length of line
 * @param[out]  req     - http request value
 * 
 * @retval      error code
 */
static error_code_e _httpd_parse_request_line(const char *line, size_t len, http_request_t *req);

/**
 * @brief       解析header，例如：Host: 169.254.85.188:9090
 * 
 * @param[in]   line
 * @param[in]   len     - length of line
 * @param[out]  hdr     - http header
 * 
 * @retval      error code
 */
static error_code_e _httpd_parse_header(const char *line, size_t len, http_header_t *hdr);

/**
 * @brief       按照http header name获取对应value
 * 
 * @param[in]   req
 * @param[in]   name
 * 
 * @retval      value
 * 
 * @note        忽略name大小写
 */
static attr_force_inline const char* _httpd_request_get_header(const http_request_t *req, const char *name)
{
    for(int i = 0; i < req->header_count; i++)
        if(strcasecmp(req->headers[i].name, name) == 0)
            return req->headers[i].value;
    return NULL;
}

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

static httpd_connection_hash_head_t g_httpd_connection_hashtable = {};

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

static httpd_connection_t* _httpd_connection_get_or_create(int fd)
{
    httpd_connection_t *conn = NULL;

    httpd_connection_t key = {.fd = fd};
    conn = httpd_connection_hash_find(&g_httpd_connection_hashtable, &key);
    if(unlikely(!conn))
    {
        conn = mp_calloc(1, sizeof(httpd_connection_t));
        pfm_ensure_ret(conn, NULL);
        conn->fd = fd;
        dbuf_init(&conn->buf);
        httpd_connection_hash_add(&g_httpd_connection_hashtable, conn);
    }

    return conn;
}

static size_t _httpd_parse_full(char *buf, size_t buf_size, http_request_t *req)
{
    if(!buf || !buf_size)
        return 0;

    pfm_ensure_ret(req, 0);

    memset(req, 0, sizeof(http_request_t));     // 清除解析结果

    const char *cursor = buf;
    size_t remain = buf_size;
    int line_len;
    error_code_e ret;

    // 1. 请求行
    line_len = _httpd_parse_find_crlf(cursor, remain);
    if(line_len < 0)
        return 0;
    ret = _httpd_parse_request_line(cursor, (size_t)line_len, req);
    if(ERR_NO_ERROR != ret)
        return 0;
    // 跳过\r\n
    cursor += line_len + 2;
    remain -= (size_t)(line_len + 2);

    // 2. headers
    while(remain > 0)
    {
        line_len = _httpd_parse_find_crlf(cursor, remain);
        if(line_len < 0)
            return 0;

        // 空行表示headers结束
        if(line_len == 0)
        {
            cursor += 2;
            remain -= 2;
            break;
        }

        // 如果headers已经满了，拒绝
        if(req->header_count >= HTTP_HEADERS_COUNT_MAX)
            return 0;

        ret = _httpd_parse_header(cursor, (size_t)line_len, &req->headers[req->header_count]);
        if(ERR_NO_ERROR != ret)
            return 0;
        req->header_count ++;

        cursor += line_len + 2;
        remain -= (size_t)(line_len + 2);
    }

    // 检查以上循环是否由于遇到\r\n\r\n退出
    size_t headers_consumed = (size_t)(cursor - buf);
    if(headers_consumed < 4 || buf[headers_consumed - 2] != '\r' || buf[headers_consumed - 1] != '\n'
       || buf[headers_consumed - 4] != '\r' || buf[headers_consumed - 3] != '\n')
        return 0;
    
    // 解析body
    size_t content_length = 0;
    const char *cl_val = _httpd_request_get_header(req, "Content-Length");
    if(cl_val)
    {
        char *endptr = NULL;
        unsigned long val = strtoul(cl_val, &endptr, 10);
        if(endptr == cl_val || val > SIZE_MAX)      // Content-Length 非法
            return 0;
        content_length = (size_t)val;
    }
    // 检查body是否齐全
    if(remain < content_length)
        return 0;
    
    req->body = cursor;
    req->body_len = content_length;

    size_t consumed = headers_consumed + content_length;

    return consumed;
}

static error_code_e _httpd_parse_request_line(const char *line, size_t len, http_request_t *req)
{
    // method
    const char *space1 = memchr(line, ' ', len);        // 找到space1指向第一个' '
    if(!space1)
        return ERR_BAD_PARAM;

    size_t method_len = (size_t)(space1 - line);
    if(method_len == 0 || method_len >= HTTP_METHOD_MAX)
        return ERR_BAD_PARAM;
    memcpy(req->method, line, method_len);
    req->method[method_len] = '\0';

    // uri
    const char *uri_start = space1 + 1;
    size_t remain = len - method_len - 1;
    const char *space2 = memchr(uri_start, ' ', remain);
    if(!space2)
        return ERR_BAD_PARAM;

    size_t uri_len = (size_t)(space2 - uri_start);
    if(uri_len == 0 || uri_len >= HTTP_URI_MAX)
        return ERR_BAD_PARAM;
    memcpy(req->uri, uri_start, uri_len);
    req->uri[uri_len] = '\0';

    // version
    const char *version_start = space2 + 1;
    size_t version_len = len - (size_t)(version_start - line);
    if(version_len == 0 || version_len >= HTTP_VERSION_MAX)
        return ERR_BAD_PARAM;
    memcpy(req->version, version_start, version_len);
    req->version[version_len] = '\0';

    return ERR_NO_ERROR;
}

static error_code_e _httpd_parse_header(const char *line, size_t len, http_header_t *hdr)
{
    // 找到:分隔name value
    const char *colon = memchr(line, ':', len);
    if(!colon)
        return ERR_BAD_PARAM;

    // name
    size_t name_len = (size_t)(colon - line);
    if(name_len == 0 || name_len >= HTTP_HEADER_NAME_MAX)
        return ERR_BAD_PARAM;
    memcpy(hdr->name, line, name_len);
    hdr->name[name_len] = '\0';

    // value
    // 先跳过后续所有空格
    const char *val_start = colon + 1;
    while(val_start < line + len && *val_start == ' ')
        val_start++;
    size_t val_len = (size_t)(line + len - val_start);
    if(val_len >= HTTP_HEADER_VALUE_MAX)
        return ERR_BAD_PARAM;
    memcpy(hdr->value, val_start, val_len);
    hdr->value[val_len] = '\0';

    return ERR_NO_ERROR;
}

static size_t _httpd_parse_connection_buf(char *buf, size_t buf_size)
{
    pfm_ensure_ret(buf && buf_size, 0);


}

void _httpd_parse_msg(int fd, dbuf_t *buf)
{
    // 获取fd对应的connection
    httpd_connection_t *connection = _httpd_connection_get_or_create(fd);
    pfm_ensure_ret_void(connection);

    // 传入的buf追加到connection对应的buf
    pfm_ensure_ret_void(ERR_NO_ERROR == dbuf_append(&connection->buf, dbuf_get_buffer(buf), dbuf_get_size(buf)));

    dbg("fd %d current buffer total size %d", fd, dbuf_get_size(&connection->buf));

    // 对当前缓冲区循环尝试解析完整请求
    size_t parse_size;
    http_request_t request;
    while(0 < (parse_size = _httpd_parse_full(dbuf_get_buffer(&connection->buf), dbuf_get_size(&connection->buf), &request)))
    {
        dbg_major("parse http dbuf size %d", parse_size);
        _httpd_parse_dump_request(&request);

        // TODO: 将request发给router进行分发构造响应
        _httpd_router_handle(fd, &request);

        dbuf_read(&connection->buf, NULL, parse_size);      // 消费掉parse_size字节
    }
}

void _httpd_parse_connection_close(int fd)
{
    pfm_ensure_ret_void(fd >= 0);

    httpd_connection_t key = {.fd = fd};
    httpd_connection_t *conn = httpd_connection_hash_find(&g_httpd_connection_hashtable, &key);
    // 存在则释放资源
    if(conn) 
    {
        httpd_connection_hash_del(&g_httpd_connection_hashtable, conn);
        dbuf_destroy(&conn->buf);
        mp_free(conn, sizeof(httpd_connection_t));
    }
}

void _httpd_parser_init()
{
    httpd_connection_hash_init(&g_httpd_connection_hashtable);
}

void _httpd_parser_deinit()
{
    // TODO: 清理hash item内存
    httpd_connection_hash_fini(&g_httpd_connection_hashtable);
}
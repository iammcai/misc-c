/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    server.c
 * @brief   httpd server实现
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

#include <unistd.h>
#include <sys/socket.h>     // for socket api
#include <sys/epoll.h>      // for epoll api
#include <netinet/in.h>     // for struct sockaddr_in
#include <pthread.h>
#include <sys/errno.h>
#include <stdio.h>
#include <sys/prctl.h>

#include "httpd/httpd_api.h"
#include "httpd/httpd_internal.h"
#define DEBUG_MOD_ID_SET    (DEBUG_MOD_HTTPD)
#include "plat/debug.h"
#include "net_comm.h"
#include "plat/atom.h"
#include "swdg/swdg.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// socket最大连接数量
#define HTTPD_LISTENT_COUNT     (64)

// httpd epoll wait interval, ms
#define HTTPD_EPOLL_WAIT        (500)

// httpd读取消息一次最大长度
#define HTTPD_READ_ONCE_SIZE    (1024)

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

/**
 * @brief       init resource for httpd server
 * 
 * @note        初始化httpd所需资源，比如socket等
 */
static void _httpd_server_init();

/**
 * @brief       deinit resource for httpd server
 * 
 * @note        释放资源
 */
static void _httpd_server_deinit();

/**
 * @brief       启动监听web socket
 */
static void _httpd_server_start();

/**
 * @brief       结束监听web socket
 */
static void _httpd_server_stop();

/**
 * @brief       handle ready fd
 * 
 * @param[in]   fd
 * 
 * @note        处理就绪的fd
 */
static void _httpd_events_ready_handle(int fd_ready);

/**
 * @brief       httpd thread routine
 */
static void* _httpd_routine(void *agrs);

/**
 * @brief       handle new connection
 * 
 * @note        处理新连接，socket加入epoll等
 */
static void _httpd_handle_new_connection(void);

/**
 * @brief       handle new message
 * 
 * @param[in]   fd
 * 
 * @note        处理非新连接的消息
 */
static void _httpd_handle_message(int fd);

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// httpd socket fd
static int g_httpd_socket_fd = -1;

// httpd epoll fd
static int g_httpd_epoll_fd = -1;

// init flag
static int g_httpd_init_done = 0;

// httpd thread id
static pthread_t g_httpd_thd_id;

// httpd thread running flag
static ATOMIC_UINT8_T g_httpd_thd_running = 0;

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

static void _httpd_server_init()
{
    // 创建socket
    g_httpd_socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    pfm_ensure_done(g_httpd_socket_fd >= 0);

    // set addr re use
    int opt = 1;
    setsockopt(g_httpd_socket_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // bind to any:9090
    struct sockaddr_in addr = {
        .sin_addr = INADDR_ANY,
        .sin_family = AF_INET,
        .sin_port = htons(MISC_C_HTTPD_TCP_PORT),
    };
    pfm_ensure_done(0 == bind(g_httpd_socket_fd, (struct sockaddr*)&addr, sizeof(addr)));

    // set nonblocking
    set_nonblocking(g_httpd_socket_fd);

    // listen
    pfm_ensure_done(0 == listen(g_httpd_socket_fd, HTTPD_LISTENT_COUNT));

    // epoll
    g_httpd_epoll_fd = epoll_create1(O_CLOEXEC);
    pfm_ensure_done(g_httpd_epoll_fd >= 0);

    // epoll add
    struct epoll_event event = {.data.fd = g_httpd_socket_fd, .events = EPOLLET | EPOLLIN};
    pfm_ensure_done(0 == epoll_ctl(g_httpd_epoll_fd, EPOLL_CTL_ADD, g_httpd_socket_fd, &event));

    g_httpd_init_done = 1;

    return;

done:
    dbg_error("httpd init error");
    if(g_httpd_epoll_fd >= 0)
        close(g_httpd_epoll_fd);
    if(g_httpd_socket_fd >= 0)
        close(g_httpd_socket_fd);

    g_httpd_init_done = 0;
}

static void _httpd_server_deinit()
{
    if(g_httpd_epoll_fd >= 0)
        close(g_httpd_epoll_fd);
    if(g_httpd_socket_fd >= 0)
        close(g_httpd_socket_fd);

    g_httpd_init_done = 0;
}

static void _httpd_server_start()
{
    pfm_ensure_ret_void(g_httpd_init_done == 1);        // 初始化完毕再启动监听

    pfm_ensure_ret_void(0 == pthread_create(&g_httpd_thd_id, NULL, _httpd_routine, NULL));
    while(!ATOM_LOAD(&g_httpd_thd_running, MORDER_RELAXED))     usleep(100 * 1000);         // 等待线程运行
}

static void _httpd_server_stop()
{
    ATOM_STORE(&g_httpd_thd_running, 0, MORDER_RELAXED);
    pthread_join(g_httpd_thd_id, NULL);                     // 等待线程结束
}

static void _httpd_events_ready_handle(int fd_ready)
{
    pfm_ensure_ret_void(fd_ready >= 0);

    if(unlikely(fd_ready == g_httpd_socket_fd))
        _httpd_handle_new_connection();
    else
        _httpd_handle_message(fd_ready);
}

static void* _httpd_routine(void *agrs)
{
    prctl(PR_SET_NAME, "httpd");
    swdg_register("httpd", HTTPD_EPOLL_WAIT * 3);

    struct epoll_event events[HTTPD_LISTENT_COUNT];

    ATOM_STORE(&g_httpd_thd_running, 1, MORDER_RELAXED);
    while(ATOM_LOAD(&g_httpd_thd_running, MORDER_RELAXED))
    {
        swdg_feed();

        int ready = epoll_wait(g_httpd_epoll_fd, events, HTTPD_LISTENT_COUNT, HTTPD_EPOLL_WAIT);
        if(ready == 0)          // timeout
            continue;
        else if(ready < 0)
        {
            if(errno == EINTR)
                continue;
            dbg_error("httpd epoll_wait error occured");
            break;
        }

        dbg("httpd ready num: %d", ready);
        // 处理事件
        for(int i = 0; i < ready; ++ i)
            _httpd_events_ready_handle(events[i].data.fd);
    }

    swdg_deregister("httpd");

    return NULL;
}

static void _httpd_handle_new_connection(void)
{
    // epoll ET + nonblock listen_fd，需要循环accept直到没有新的连接
    while(1)
    {
        struct sockaddr_in addr;
        socklen_t addr_len = sizeof(addr);

        int conn_fd = accept(g_httpd_socket_fd, (struct sockaddr*)&addr, &addr_len);
        if(conn_fd < 0)
        {
            if(errno == EAGAIN || errno == EWOULDBLOCK)     // 结束
                break;
            else if(errno == EINTR)         // 被信号打断
                continue;
            else
            {
                dbg_error("error occur while accept: %s", strerror(errno));
                break;
            }
        }

        // conn_fd非阻塞，加入epoll监听
        set_nonblocking(conn_fd);
        struct epoll_event ev = {
            .data.fd = conn_fd,
            .events = EPOLLIN || EPOLLET,
        };
        pfm_ensure_continue(0 == epoll_ctl(g_httpd_epoll_fd, EPOLL_CTL_ADD, conn_fd, &ev));

        dbg_major("add new connection for fd %d", conn_fd);
    }
}

static void _httpd_handle_message(int fd)
{
    // epoll ET + nonblocking fd，需要一次性读取完
    dbuf_t dbuf;
    dbuf_init(&dbuf);
    char temp_buf[HTTPD_READ_ONCE_SIZE];        // 临时缓冲，单次read用

    while(1)
    {
        ssize_t rd_bytes = read(fd, temp_buf, HTTPD_READ_ONCE_SIZE);
        if(rd_bytes > 0)
        {
            dbuf_append(&dbuf, temp_buf, rd_bytes);     // 加到dbuf中
        }
        else if(rd_bytes < 0)       // 读取完毕or出错
        {
            if(errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            else if(errno == EINTR)
                continue;
            else
            {
                dbg_error("httpd read for fd %d fail: %s", fd, strerror(errno));
                _httpd_parse_connection_close(fd);
                close(fd);
                break;
            }
        }
        else if(rd_bytes == 0)      // 对端关闭连接，需要释放资源
        {
            dbg_major("httpd read byte 0, close connection for fd %d", fd);
            _httpd_parse_connection_close(fd);
            close(fd);
            break;
        }
    }

    if(dbuf_get_size(&dbuf))
    {
        dbg("fd %d read done, msg size %d, next step: parse", fd, dbuf_get_size(&dbuf));
        _httpd_parse_msg(fd, &dbuf);
    }

    dbuf_destroy(&dbuf);
}

void httpd_module_init()
{
    _httpd_server_init();       // 初始化server需要的socket等
    _httpd_parser_init();       // parser初始化

    _httpd_server_start();      // 启动web socket监听
}

void httpd_module_exit()
{
    _httpd_server_stop();       // 结束socket监听线程

    _httpd_parser_deinit();     // 归还parser资源
    _httpd_server_deinit();     // 归还socket资源等
}
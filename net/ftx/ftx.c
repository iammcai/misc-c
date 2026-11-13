/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    ftx.c
 * @brief   零拷贝发包实现
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-07-08
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-07-08 | cai | Initial creation.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include <unistd.h>
#include <string.h>
#include <sys/socket.h>     // for socket
#include <net/ethernet.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <arpa/inet.h>
#include <linux/if_packet.h>
#include <sys/prctl.h>

#include "ftx/ftx.h"
#include "mp/mp_slab.h"
#include "msg_q/msg_q.h"
#include "cli/cli.h"
#include "swdg/swdg.h"
#define DEBUG_MOD_ID_SET        (DEBUG_MOD_FTX)
#include "plat/debug.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

// 发包缓冲区大小，4MB
#define FTX_TX_BUFFER_SIZE  (4 << 20)

// 发包消息队列长度
#define FTX_TX_MSGQ_SIZE    (64)

// 报文长度
#define FTX_FRAME_SIZE      (1600)

// ftx等待消息队列时长
#define FTX_MSGQ_WAIT_TIME      (2000)

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

// 报文信息
typedef struct{
    char *packet;       // 报文内容，需要动态申请
    uint16_t len;       // 有效长度
}ftx_packet_t;

// tx报文统计信息
typedef struct{
    ATOMIC_UINT64_T tx_count;       // 主动发送数量
    ATOMIC_UINT64_T tx_size;        // 主动发送大小，单位B
}ftx_stats_t;

// ftx管理结构定义
struct ftx_s{
    const char *if_name;    // 接口名
    int if_index;           // 接口index
    uint8_t if_mac[MAC_ADDR_SIZE];  // 接口mac
    struct in_addr ipv4_addr;       // 接口ip，网络字节序
    char ipv4_str[INET_ADDRSTRLEN];   // ip字符串

    int raw_fd;             // SOCKET_RAW 使用的fd
    struct sockaddr_ll dest;    // 缓存目的

    int udp_fd;             // UDP socket

    msg_q_t *tx_q;          // 消息队列，存储发包信息
    pthread_t tx_tid;       // 发包线程
    ftx_stats_t stat;       // 统计数据

    unsigned char status;   // 工作状态

    ftx_hash_item_t item;   // item
};

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

// 全局哈希表，管理所有ftxor
static ftx_hash_head_t g_ftx_hash = {};
// hash lock
static ev_rwlock_t g_ftx_hash_rwlock = EV_RWLOCK_INITIALIZER;

// 声明发包使用的slab attr
declare_mem_type_slab(ftx, 8, 8, 8, 2048, 2048, 2048, 512, 16, 16, 8, 8)

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

/**
 * @brief       cmp two ftx_t
 * 
 * @param[in]   f1  - ftx 1
 * @param[in]   f2  - ftx 2
 * 
 * @retval      cmp result
 * 
 * @note        cmp by ifname
 */
static attr_pure_inline int _ftx_cmp(ftx_t *f1, ftx_t *f2)
{
    assert(f1 && f2 && f1->if_name && f2->if_name);
    return strcmp(f1->if_name, f2->if_name);
}

/**
 * @brief       hash ftxor
 * 
 * @param[in]   f   - ftxor
 * 
 * @retval      hash val
 * 
 * @note        hash by ifname
 */
static attr_pure_inline unsigned int _ftx_hash(ftx_t *f)
{
    assert(f && f->if_name);
    return type_hash_jhash(f->if_name, strlen(f->if_name), 0);
}

// 定义ftx哈希表操作
declare_hash(ftx, ftx, ftx_t, item, 2, 31, _ftx_cmp, _ftx_hash);

/**
 * @brief       init raw socket for ftxor
 * 
 * @param[in]   ftxor
 * 
 * @retval      error code
 */
static error_code_e _ftx_raw_socket_init(ftx_t *ftxor);

/**
 * @brief       init udp socket for ftxor
 * 
 * @param[in]   ftxor
 * 
 * @retval      error code
 */
static error_code_e _ftx_udp_socket_init(ftx_t *ftxor);

/**
 * @brief       clean up ftxor
 * 
 * @param[in]   ftxor   - ftx or
 */
static attr_force_inline void _ftx_cleanup(ftx_t *ftxor)
{
    // 关闭socket
    if(ftxor->raw_fd >= 0)
    {
        close(ftxor->raw_fd);
        ftxor->raw_fd = -1;
    }
    if(ftxor->udp_fd >= 0)
    {
        close(ftxor->raw_fd);
        ftxor->udp_fd = -1;
    }

    // 释放内存
    mp_free((char*)ftxor->if_name, strlen(ftxor->if_name));
    mp_free(ftxor, sizeof(ftx_t));
}

/**
 * @brief       tx routine
 * 
 * @param[in]   ftxor
 * 
 * @note        监听消息队列，批量发包
 */
static void* _ftx_tx_routine(void *args);

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

static error_code_e _ftx_raw_socket_init(ftx_t *ftxor)
{
    pfm_ensure_ret(ftxor, ERR_BAD_PARAM);

    // 创建socket
    ftxor->raw_fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if(ftxor->raw_fd < 0)
    {
        dbg_error("create raw socket fail");
        return ERR_FTX_SOCKET_FAIL;
    }

    // 获取接口索引并绑定
    struct ifreq ifr = {};
    strncpy(ifr.ifr_name, ftxor->if_name, IF_NAMESIZE-1);
    if(ioctl(ftxor->raw_fd, SIOCGIFINDEX, &ifr) < 0)
    {
        dbg_error("get if index fail");
        return ERR_FTX_IOCTL_FAIL;
    }
    ftxor->if_index = ifr.ifr_ifindex;
    // 获取接口mac
    if(-1 == ioctl(ftxor->raw_fd, SIOCGIFHWADDR, &ifr))
    {
        dbg_error("ioctl get hwaddr fail");
        return ERR_FTX_IOCTL_FAIL;
    }
    memcpy(ftxor->if_mac, ifr.ifr_hwaddr.sa_data, MAC_ADDR_SIZE);
    // 获取接口ip
    if(0 == ioctl(ftxor->raw_fd, SIOCGIFADDR, &ifr))
    {
        struct sockaddr_in *ip_addr = (struct sockaddr_in *)&ifr.ifr_addr;
        ftxor->ipv4_addr = ip_addr->sin_addr;   // 保存网络字节序
        inet_ntop(AF_INET, &ip_addr->sin_addr, ftxor->ipv4_str, INET_ADDRSTRLEN);
    }
    else
        dbg_error("ioctl get ip addr fail, err: %s", strerror(errno));

    // 设置发包目的
    ftxor->dest.sll_family = AF_PACKET;
    ftxor->dest.sll_ifindex = ftxor->if_index;  // 设置发包接口ifindex
    ftxor->dest.sll_protocol = htons(ETH_P_ALL);
    ftxor->dest.sll_halen = ETH_ALEN;       // 设置mac长度

    // 设置缓冲区大小，失败报警
    int txbuf_size = FTX_TX_BUFFER_SIZE;
    if(setsockopt(ftxor->raw_fd, SOL_SOCKET, SO_SNDBUF, &txbuf_size, sizeof(txbuf_size)) < 0)
        dbg_error("set tx buffer size fail");

    return ERR_NO_ERROR;
}

static error_code_e _ftx_udp_socket_init(ftx_t *ftxor)
{
    pfm_ensure_ret(ftxor, ERR_BAD_PARAM);

    // 创建udp socket
    ftxor->udp_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if(ftxor->udp_fd < 0)
    {
        dbg_error("create udp socket fail");
        return ERR_FTX_SOCKET_FAIL;
    }

    // socket绑定到指定网卡
    if(setsockopt(ftxor->udp_fd, SOL_SOCKET, SO_BINDTOIFINDEX, &ftxor->if_index, sizeof(ftxor->if_index)) < 0)
    {
        dbg_error("bind udp socket fail");
        return ERR_FTX_SOCKET_FAIL;
    }

    // 绑定接口IP，端口自动选择
    struct sockaddr_in addr = {0};
    if(0 != ftxor->ipv4_addr.s_addr)
    {
        addr.sin_family = AF_INET;
        addr.sin_port = htons(0);   // 自动选择端口
        memcpy(&addr.sin_addr, &ftxor->ipv4_addr, sizeof(struct in_addr));
        if(bind(ftxor->udp_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0)
        {
            dbg_error("bind udp socket fail");
            return ERR_FTX_SOCKET_FAIL;
        }
    }

    return ERR_NO_ERROR;
}

void _ftx_init(const char *if_name)
{
    // 检查接口真实情况，未linkup或者无ip addr的接口不初始化
    if_status_t status = {};
    error_code_e ret = if_status_get(if_name, &status);
    if(ERR_NO_ERROR != ret || status.has_ipv4 == 0 || status.linkup == 0)
    {
        dbg_error("if %s status error, stop init ftxor", if_name);
        return;
    }

    // 检查是否已存在
    ftx_t key = {.if_name = if_name};
    const ftx_t *result = NULL;
    ev_with_rdlock(&g_ftx_hash_rwlock)
        result = ftx_hash_find(&g_ftx_hash, &key);
    if(result)
        return;

    ftx_t *ftxor = mp_calloc(1, sizeof(ftx_t));
    ftxor->if_name = mp_strdup(if_name);    // 动态申请字符串空间
    ftxor->raw_fd = -1;
    ftxor->if_index = -1;
    ftxor->udp_fd = -1;

    // 设置raw socket
    if(ERR_NO_ERROR != _ftx_raw_socket_init(ftxor))
        goto cleanup;

    // 设置UDP socket
    if(ERR_NO_ERROR != _ftx_udp_socket_init(ftxor))
        goto cleanup;

    // 设置标志
    ATOM_STORE(&ftxor->status, 1, MORDER_RELEASE);

    // 加入全局哈希表
    ev_with_wrlock(&g_ftx_hash_rwlock)
        ftx_hash_add(&g_ftx_hash, ftxor);
    // 创建消息队列
    ftxor->tx_q = msg_q_create(ftxor->if_name, FTX_TX_MSGQ_SIZE, sizeof(ftx_packet_t));
    // 创建发包线程
    pthread_create(&ftxor->tx_tid, NULL, _ftx_tx_routine, ftxor);

    dbg_major("ftxor on interface %s init ok", ftxor->if_name);
    return;

cleanup:
    _ftx_cleanup(ftxor);
}

void _ftx_deinit(const char *if_name)
{
    pfm_ensure_ret_void(if_name);

    // 查找对应的ftxor是否存在
    ftx_t key = {.if_name = if_name};
    ftx_t *ftxor = NULL;
    ev_with_rdlock(&g_ftx_hash_rwlock)
       ftxor = ftx_hash_find(&g_ftx_hash, &key);
    if(!ftxor)
        return;

    // 结束发包监听线程
    ATOM_STORE(&ftxor->status, 0, MORDER_RELEASE);
    pthread_join(ftxor->tx_tid, NULL);

    // 清除资源，从哈希表中移除
    msg_q_destroy(&ftxor->tx_q);
    ev_with_wrlock(&g_ftx_hash_rwlock)
        ftx_hash_del(&g_ftx_hash, ftxor);
    _ftx_cleanup(ftxor);
}

static void* _ftx_tx_routine(void *args)
{
    ftx_t *ftxor = (ftx_t*)args;
    ftx_packet_t packet_batch[FTX_TX_MSGQ_SIZE] = {};   // 待发送报文信息
    struct mmsghdr mmsg[FTX_TX_MSGQ_SIZE] = {};         // 内核消息
    struct iovec iov[FTX_TX_MSGQ_SIZE] = {};

    char buf[16] = {};
    snprintf(buf, sizeof(buf), "ftx_%s", ftxor->if_name);
    prctl(PR_SET_NAME, buf);
    swdg_register(buf, FTX_MSGQ_WAIT_TIME * 3);

    // 初始填充消息
    int i = 0;
    for(; i < FTX_TX_MSGQ_SIZE; ++ i)
    {
        mmsg[i].msg_hdr.msg_name = &ftxor->dest;
        mmsg[i].msg_hdr.msg_namelen = sizeof(ftxor->dest);
        mmsg[i].msg_hdr.msg_iov = &iov[i];
        mmsg[i].msg_hdr.msg_iovlen = 1;
    }

    while(ATOM_LOAD(&ftxor->status, MORDER_ACQUIRE))
    {
        // feed
        swdg_feed();

        // 超时等待消息
        int pendings = 0;
        msg_q_ret_type_e ret = _msg_q_pop(ftxor->tx_q, sizeof(ftx_packet_t), msg_q_wait_timeout, FTX_MSGQ_WAIT_TIME, &packet_batch[pendings]);
        if(ret == msg_q_ret_non_msg)    // 没有消息，continue
            continue;
        
        iov[pendings].iov_base = packet_batch[pendings].packet;
        iov[pendings].iov_len = packet_batch[pendings].len;

        // 非阻塞取完所有剩余信息，最多一次拿64个
        pendings ++;
        while(pendings < FTX_TX_MSGQ_SIZE && msg_q_ret_ok == _msg_q_pop(ftxor->tx_q, sizeof(ftx_packet_t), msg_q_no_wait, 0, &packet_batch[pendings]))
        {
            iov[pendings].iov_base = packet_batch[pendings].packet; // 设置报文内容
            iov[pendings].iov_len = packet_batch[pendings].len;     // 更新长度
            ++ pendings;
        }

        // 通过sendmmsg批量发送
        int remains = pendings;
        struct mmsghdr *ptr = mmsg;
        ftx_packet_t *pkt_ptr = packet_batch;
        while(remains > 0)
        {
            int send = sendmmsg(ftxor->raw_fd, ptr, remains, MSG_DONTWAIT);
            if(send < 0)
            {
                if(errno == EAGAIN || errno == EWOULDBLOCK)     // 等待一下
                {
                    usleep(50); // sleep 50us重新尝试
                    continue;
                }
                else        // 出现异常
                {
                    dbg_error("sendmmsg error occur");
                    break;
                }
            }

            // dbg_major("send %d packet ok", send);

            // 统计信息更新
            ATOM_FETCH_ADD(&ftxor->stat.tx_count, send, MORDER_ACQ_REL);
            // 统计数据，释放内存
            uint64_t size = 0;
            for(int j = 0; j < send; ++ j)
            {
                size += pkt_ptr[j].len;
                mp_slab_node_put(pkt_ptr[j].packet);
            }
            ATOM_FETCH_ADD(&ftxor->stat.tx_size, size, MORDER_ACQ_REL);

            pkt_ptr += send;
            ptr += send;
            remains -= send;
        }
    }

    // 退出，需要回收资源
    swdg_deregister(buf);

    return NULL;
}

void _ftx_send(const char *if_name, void *ctx, unsigned int len)
{
    assert(if_name && ctx);

    // 获取接口
    ftx_t key = {.if_name = if_name};
    ftx_t *ftxor = NULL;
    ev_with_rdlock(&g_ftx_hash_rwlock)
        ftxor = ftx_hash_find(&g_ftx_hash, &key);
    if(!ftxor)
    {
        mp_slab_node_put(ctx);  // 释放内存
        return;
    }

    ftx_packet_t packet = {
        .packet = ctx, 
        .len = len
    };

    // 推送到消息队列中
    while(ATOM_LOAD(&ftxor->status, MORDER_ACQUIRE))
        if(msg_q_ret_ok == _msg_q_push(ftxor->tx_q, &packet, sizeof(packet)))
            break;

    //dbg_major("push msg to send packet ok");
}

void _ftx_send_udp(const char *if_name, uint32_t dip, uint16_t dport, void *ctx, unsigned int len)
{
    assert(if_name && dip && dport && ctx && len);

    // 获取ftxor
    ftx_t key = {.if_name = if_name};
    ftx_t *ftxor = NULL;
    ev_with_rdlock(&g_ftx_hash_rwlock)
        ftxor = ftx_hash_find(&g_ftx_hash, &key);
    if(!ftxor)
    {
        dbg_error("Find ftxor fail");
        return;
    }
    if(!ATOM_LOAD(&ftxor->status, MORDER_ACQUIRE))
    {
        dbg_error("Ftxor status not ok");
        return;
    }

    struct sockaddr_in dest_addr = {};
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(dport);
    dest_addr.sin_addr.s_addr = htonl(dip);

    ssize_t sent_bytes = sendto(ftxor->udp_fd, ctx, len, 0, &dest_addr, sizeof(dest_addr));
    if(sent_bytes < 0)
    {
        if(errno == EAGAIN || errno == EWOULDBLOCK)
        {
            dbg("udp socket busy");
            return;
        }
        dbg_error("udp sendto fail: %s", strerror(errno));
        return;
    }

    if(sent_bytes != len)
        dbg_error("sendto truncated, expected: %zu, sent %zu", len, sent_bytes);

    ATOM_FETCH_ADD(&ftxor->stat.tx_count, 1, MORDER_ACQ_REL);
    int len_tot = len + sizeof(pkthdr_l2_t) + sizeof(pkthdr_ipv4_t) + sizeof(pkthdr_udp_t); // 计算总长度
    ATOM_FETCH_ADD(&ftxor->stat.tx_size, len_tot, MORDER_ACQ_REL);

    // 释放内存
    mp_slab_node_put(ctx);

    return;
}

int ftx_status_get(const char *if_name)
{
    pfm_ensure_ret(if_name, 0);

    // 获取接口
    ftx_t key = {.if_name = if_name};
    ftx_t *ftxor = NULL;
    ev_with_rdlock(&g_ftx_hash_rwlock)
        ftxor = ftx_hash_find(&g_ftx_hash, &key);

    if(!ftxor)
        return 0;

    return ATOM_LOAD(&ftxor->status, MORDER_RELAXED);
}

error_code_e ftx_mac_get(const char *if_name, uint8_t *mac_addr)
{
    pfm_ensure_ret(mac_addr, ERR_BAD_PARAM);

    // 获取接口
    ftx_t key = {.if_name = if_name};
    ftx_t *ftxor = NULL;
    ev_with_rdlock(&g_ftx_hash_rwlock)
        ftxor = ftx_hash_find(&g_ftx_hash, &key);
    pfm_ensure_ret(ftxor, ERR_NT_IF_ERROR);

    memcpy(mac_addr, ftxor->if_mac, MAC_ADDR_SIZE);

    return ERR_NO_ERROR;
}

error_code_e ftx_ip_get(const char *if_name, uint32_t *ip_addr)
{
    pfm_ensure_ret(ip_addr, ERR_BAD_PARAM);

    // 获取接口
    ftx_t key = {.if_name = if_name};
    ftx_t *ftxor = NULL;
    ev_with_rdlock(&g_ftx_hash_rwlock)
        ftxor = ftx_hash_find(&g_ftx_hash, &key);
    pfm_ensure_ret(ftxor, ERR_NT_IF_ERROR);

    *ip_addr = ftxor->ipv4_addr.s_addr;

    return ERR_NO_ERROR;
}

void ftxor_dump_cli_hook(cli_ctx_t *ctx, unsigned char argc, char* agrv[])
{
    char temp_buf[512] = {};
    ev_with_rdlock(&g_ftx_hash_rwlock)
    {
        ftx_t *ftxor = ftx_hash_first(&g_ftx_hash);
        while(ftxor)
        {
            snprintf(temp_buf + strlen(temp_buf), sizeof(temp_buf) - strlen(temp_buf),
                "\n********************************\nif_name: %s\nif_index: %d\nif_mac: %02x-%02x-%02x-%02x-%02x-%02x\n"
                "if_ipv4: %s\n"
                "status: %s\n\ntx_count: %lu\ntx_size: %lu Bytes\n" "********************************\n\n", 
                ftxor->if_name, ftxor->if_index,
                ftxor->if_mac[0],ftxor->if_mac[1],ftxor->if_mac[2],
                ftxor->if_mac[3],ftxor->if_mac[4],ftxor->if_mac[5],
                ftxor->ipv4_str,
                ATOM_LOAD(&ftxor->status, MORDER_ACQUIRE) ? "ready" : "invalid",
                ATOM_LOAD(&ftxor->stat.tx_count, MORDER_ACQUIRE),
                ATOM_LOAD(&ftxor->stat.tx_size, MORDER_ACQUIRE)
            );
            ftxor = ftx_hash_next(&g_ftx_hash, ftxor);
        }
    }
    cli_printf(ctx, "%s", temp_buf);
}

void ftx_module_init(void)
{
    // 初始化哈希表
    ftx_hash_init(&g_ftx_hash);

    mem_type_attr_register(ftx);

    dbg_major("ftx module init ok");
}

void ftx_module_exit(void)
{
    // 清除hashtabe中的ftxor
    ev_with_rdlock(&g_ftx_hash_rwlock)
    {
        while(ftx_hash_count(&g_ftx_hash))
        {
            ftx_t *ftxor = ftx_hash_first(&g_ftx_hash);
            ftx_hash_del(&g_ftx_hash, ftxor);
            dbg_always("ftxor for if: %s lack deinit, please check", ftxor->if_name);
        }
    }

    ftx_hash_fini(&g_ftx_hash);
}
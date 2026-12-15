# MISC-C

[![Stars](https://img.shields.io/github/stars/iammcai/misc-c?style=flat-square&cacheSeconds=3600)](https://github.com/iammcai/misc-c/stargazers)
[![Forks](https://img.shields.io/github/forks/iammcai/misc-c?style=flat-square&cacheSeconds=3600)](https://github.com/iammcai/misc-c/forks)
[![Last Commit](https://img.shields.io/github/last-commit/iammcai/misc-c?style=flat-square)](https://github.com/iammcai/misc-c/commits)
[![C](https://img.shields.io/badge/C-99.5%25-00599C?style=flat-square&logo=c&logoColor=white)](https://en.wikipedia.org/wiki/C_(programming_language))
[![CMake](https://img.shields.io/badge/CMake-0.5%25-064F8C?style=flat-square&logo=cmake&logoColor=white)](https://cmake.org/)

> 🚀 一套高性能、可复用的 C 语言基础设施组件库，用于个人学习与能力提升。

项目同步更新于个人公众号 **codeFishh**，欢迎关注 & Star ⭐

---

## 📋 目录

- [项目简介](#-项目简介)
- [组件列表](#-组件列表)
  - [数据结构](#数据结构)
  - [组件](#组件)
  - [管理组件](#管理组件)
  - [应用组件](#应用组件)
- [快速开始](#-快速开始)
- [构建](#-构建)
- [性能对比](#-性能对比)

---

## 📖 项目简介

**MISC-C** 是一个专注于**高性能**和**低开销**的 C 语言基础设施组件库，并基于此开发上层业务。核心设计理念包括：

- **侵入式数据结构**：将结构体嵌入用户数据，减少内存分配与指针间接访问开销
- **无锁/低锁并发**：原子操作 + 无锁队列 + 轻量锁，规避传统互斥锁带来的性能瓶颈
- **用户态优化**：用户态定时器规避系统调用开销，适用于高频超时场景
- **基于组件实现管理APP**：支持CLI、Web管理
- **练习内核驱动开发**

![cli](docs/images/rm_cli.png)

![web](docs/images/rm_web.png)

---

## 🧩 组件列表

### 数据结构

| 组件 | 描述 | 状态 |
|------|------|------|
| **侵入式链表** | 性能优于非侵入式链表 | ✅ 完成 |
| **侵入式哈希表** | 性能优于非侵入式哈希 | ✅ 完成 |
| **侵入式原子 SPSC 队列** | 单生产者单消费者无锁队列，性能优于 mutex + 队列 | ✅ 完成 |
| **原子 MPMC 队列** | 多生产者多消费者无锁队列，已解决 ABA 问题 | 待解决Use-After-Free问题 |
| **侵入式堆** | 用于优先队列等场景 | ✅ 完成 |
| **侵入式跳表** | 有序数据结构，支持快速查找 | ✅ 完成 |

### 组件

| 组件 | 描述 | 状态 |
|------|------|------|
| **事件驱动线程框架** | 基于事件循环的线程模型 | ✅ 完成 |
| **用户态锁框架** | 支持自动加锁/解锁，实现自旋锁、读写锁，性能优于 `pthread_mutex` | ✅ 完成 |
| **内存池** | 支持跨线程分配回收，性能优于 `calloc`/`free`，支持节点大小固定、灵活申请 | ✅ 完成 |
| **消息队列** | 支持多发送者单接收者模型 | ✅ 完成 |
| **线程池** | 复用线程，降低创建销毁开销，提升任务响应速度 | ✅ 完成 |
| **高精度定时器** | 基于 `timerfd` + `epoll` 实现 | ✅ 完成 |
| **用户态定时器** | 规避系统调用和内核上下文切换，适用于高频超时场景 | ✅ 完成 |
| **Reactor事件调度器** | 将系统中的fd集中管理，事件统一调度。目前集中了fd事件 | ✅ 完成 |
| **Json Builer** | 简单的json builder，用于web服务构建json格式数据 | ✅ 完成 |
| **Dynamic Buffer** | 建议buffer库，进行SSO（小对象）优化，用于支持不定长Buffer构建 | ✅ 完成 |
| **syslog日志库** | 简易本地日志库 | ✅ 完成 |
| **滤波器** | 滤波框架 | ✅ 完成，目前支持均值、一阶低通、卡尔曼、限幅滤波... |
| **排序** | 通用排序接口 | ✅ 完成，目前支持插入排序、快速排序（stdlib）... |
| **FSM** | 通用FSM（有限状态机）框架 | ✅ 完成|

### 管理组件

| 组件 | 描述 | 状态 |
|------|------|------|
| **简易 CLI 服务** | 基于GUN Readline，自行实现前缀树（Trie）存储命令，支持参数解析、自动补全、历史记录 | ✅ 完成 |
| **简易 WEB 服务** | 实现简单的web服务器，使用端口`8080` | 待完善 |

### 应用组件

| 组件 | 描述 | 状态 |
|------|------|------|
| **零拷贝抓包模块** | 底层使用 socket + ring_buffer + mmap + epoll | ✅ 完成 |
| **发包模块** | 支持主动发送报文 | 目前支持RAW_SOCKET自定义发包 |
|**ARP探测/扫描**|基于收发模块，实现ARP探测/扫描，通过ip获取mac|✅完成|
|**PING**|基于收发模块，实现PING工具|✅完成|
|**TFTP**|基于收发模块，实现TFTP客户端、服务器|完成TFTP客户端|

### 外设控制

| 外设 | 描述 | 状态 |
|------|------|------|
|三引脚LED模块|使用gpio控制输出给IN引脚来控制LED模块亮灭|完成|
|SHT30温湿度计|使用i2c通信，通过Hwmon子系统将数据暴露给用户|完成|
|BH1750光照传感器|使用i2c通信，通过IIO子系统将数据暴露给用户|完成|
|SSD1306 0.96寸OLED显示屏|使用spi通信，接收用户程序输入显示到屏幕|完成|

---

## 架构管理

Misc-C最初使用单进程多线程，计划逐步演变为多进程

|进程名|业务|
|---|---|
|Core|核心进程，大部分模块位于此。进行所有进程心跳监控|
|Rpc|一个Rpc Broker，负责rpc请求路由转发|
|Syslog|日志进程，接收所有写日志请求|

---

## 🚀 快速开始

### 依赖

- C 编译器（支持 C11 及以上）
- CMake 3.10+
- CLI框架依赖GUN Readline，需要安装

```bash
sudo apt install libreadline-dev
```

### 构建

```bash
git clone https://github.com/iammcai/misc-c.git
cd misc-c
mkdir build && cd build
cmake ..
make
```

### 运行测试

在`build`目录执行编译产物，即可运行程序

```bash
sudo ./proc/Core
```

在项目根目录运行`cppcheck.sh`脚本，可在`cppcheck_html`目录下查看代码检查结果

---

## 📊 性能对比

| 组件 | 对比对象 | 性能优势 |
|------|----------|----------|
| 侵入式链表 | 非侵入式链表 | 更少内存分配，更高缓存友好性 |
| 用户态自旋锁 | `pthread_mutex` | 更低锁开销 |
| 内存池 | `calloc`/`free` | 更快分配/释放，减少内存碎片 |
| 用户态定时器 | `timerfd` 方案 | 规避系统调用，适用于高频场景 |

> 📌 具体性能数据请参考 `test/` 目录下的基准测试代码。

---

## 🙏 致谢

感谢所有关注本项目的开发者，欢迎提交 Issue 和 PR！

---

**📮 联系 & 关注**

- 公众号：codeFishh
- GitHub：[iammcai](https://github.com/iammcai)
- E-Mail：sybstudy@yeah.net
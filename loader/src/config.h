/*
 * GTA6 字幕增强 —— 逆向常量集中配置
 * 所有游戏进程内地址 / 槽位 / 路径均取自旧 cf4c 逆向笔记，FW6.02 / PPSA38500。
 * 注意：地址为 eboot.bin 进程内虚拟地址，通过 kernel_proc_* 跨进程访问。
 */
#pragma once

#include <stdint.h>

/* ---- 目标游戏 ---- */
#define GAME_TITLE_ID        "PPSA38500"
#define GAME_TITLE_TAIL      "38500"
#define GAME_PROC_COMM       "eboot.bin"

/* ---- 二创版本号（基点原作者 v0.7.1，每次发布 +0.001） ---- */
#define VICE_VERSION         "1.1.39"

/* ---- 挂点 A：邮箱/队列回调（不与 Leonida 冲突） ---- */
#define HOOK_A_SLOT          0x6f5d311UL   /* 槽（游戏函数指针表） */
#define HOOK_A_STUB          0x8a0fea0UL   /* 旧桩落地地址（游戏进程内） */

/* ---- 挂点 B：GFx OnAcquire（与 Leonida 冲突点） ---- */
#define HOOK_B_SLOT          0xa6caff0UL   /* 槽（冲突点） */
#define HOOK_B_STUB          0x50c6f00UL   /* 旧桩落地地址（游戏进程内） */

/* ---- 运行时指针（游戏进程内） ---- */
#define PTR_RW_MBOX         0xe4d8000UL
#define PTR_OLD_TRAMP       0xe4d8010UL   /* old 跳板存放 */
#define PTR_HUD             0x10333fa440UL

/* ---- 原生跳板 / Leonida 校验基准 ---- */
#define NATIVE_TRAMP_B      0x1b53b30UL   /* 槽 B 原生跳板（Leonida 期望基准） */
#define HOOK_C_SLOT         0xa7df5a0UL   /* Leonida 另一校验槽（ImageCreator） */
#define NATIVE_TRAMP_C      0x90f0c10UL   /* 槽 C 期望基准 */
#define HOOK_D_SLOT         0xa7ea780UL   /* Leonida 第三挂点（真机观测同批写入） */

/* ---- Leonida 桩地址段（真机观测：0x92004350a1，基址段 0x9200000000） ---- */
#define LEONIDA_STUB_LO     0x9200000000UL
#define LEONIDA_STUB_HI     0x9200ffffffffUL

/* ---- 数据目录 / 哨兵 ---- */
#define DATA_DIR            "/data/vicehud"
#define LOG_PATH            "/data/vicehud/vicehud.log"
#define LOADER_LOG_PATH     "/data/vicehud/loader.log"
#define PID_PATH            "/data/vicehud/vicehud.pid"   /* 业务 daemon 自写，壳不占用 */
#define LOADER_PID_PATH     "/data/vicehud/loader.pid"    /* 壳自身独立 pid，便于单实例去重/点名结束 */
#define STOP_PATH           "/data/vicehud/stop"
#define BANKS_PATH          "/data/vicehud/vicehud_banks.vhb"
#define BANK_IDX_PATH       "/data/vicehud/vicehud.vhi"

/* ---- 网页配置服务（浏览器访问 真机IP:WEB_PORT） ---- */
#define WEB_PORT            10271
#define CONFIG_INI_PATH     "/data/vicehud/config.ini"
/* 单连接 recv 上限（字节），防止畸形请求把线程卡在读取上。 */
#define WEB_RECV_BUF        8192

/* ---- 常驻 / 门控参数 ---- */
#define POLL_INTERVAL_SEC   2     /* 未找到游戏时轮询间隔 */
#define HEARTBEAT_SEC       1     /* 心跳检查间隔 */
#define HEARTBEAT_LOG_SEC   30    /* 存活心跳日志间隔（秒），避免日志刷屏 */
/* 门控：等待 Leonida 就位的窗口。
 * 真机时序：eboot 出现后 Leonida 要等到进入故事模式才挂钩 B/C/D 槽（实测
 * 晚约 20~30s，loading screen 期间槽位一直是原生跳板）。窗口内 B/C/D 任一
 * 落入 Leonida 桩段 0x9200... 即就绪、整包投递；窗口内槽位保持原生则持续
 * 等待、绝不抢原生槽；超时仍原生才按本局未开 Leonida 兜底投递。 */
#define LEONIDA_WAIT_SEC    45
/* Leonida 桩段出现后的就位缓冲：再稳定等待这段时间，让 Leonida 的 GFx 叠层
 * 挂钩完全装好，再整包投递业务，避免抢在它叠层就绪之前 attach。 */
#define LEONIDA_SETTLE_SEC   2
#define GUARD_REQUIRE_LEONIDA  1  /* 1=按下面门控分流；0=不等待直接投递 */
/* 超时兜底：长窗口后 B 槽仍是原生跳板（本局未启用 Leonida）时，是否放行投递。
 * 1=兜底放行（没开 Leonida 也保证字幕可用）；0=严格等待（槽不出现 Leonida/自己桩就一直不投）。 */
#define LEONIDA_FALLBACK_PROCEED 1
#define REDEPLOY_ON_STUB_LOST 1   /* 心跳期自己桩被冲掉则兜底重投一次（不重复弹通知） */
/* 重投安全门槛：桩丢失需连续 N 拍确认，且投递前二次复核进程仍存活，
 * 避免游戏退出边缘读槽失败返 0 被误判丢桩、对濒死进程投递镜像触发内核 panic。 */
#define REDEPLOY_CONFIRM_TICKS 2

/* ---- 本机投递通道（elfldr，参照 ref 壳：127.0.0.1:9021） ---- */
#define DEPLOY_PORT         9021
#define DEPLOY_CHUNK        0x10000  /* 64KB 分块 */
#define DEPLOY_RETRY_MAX    600    /* 投递重试次数（配合心跳秒数） */

/* ---- 通知文案 ---- */
/* 启动时一次：带署名，仅壳进程拉起瞬间弹。 */
#define NOTIFY_STARTUP     "ViceHUD：字幕增强 等待GTA6启动...  By鱼加面"
/* 启动紧随署名卡之后，单独再弹一张：原作者出处 + 网页设置地址（IP 运行时取本机，端口 WEB_PORT）。 */
#define NOTIFY_SOURCE_PREFIX  "源代码 vyouweiyou\n设置网页 "
/* 每局新投递：无署名，业务挂上后弹；兜底重投不弹。 */
#define NOTIFY_READY       "GTA6 字幕增强已开启"

/* ---- 内核 proc.p_comm 偏移（FW6.02，89 进程共识实测 0x5c4；comm 区 16B 含 \0） ---- */
#define KERN_P_COMM_OFFSET   0x5c4
#define SHELL_PROC_NAME      "yjm_ghud"   /* 壳自身独立进程名，ASCII ≤15，便于识别/结束 */

/* Orbis 专属 setprocname syscall（SDK rtld_payload_new 内部即用它设进程名）。
 * 签名 (pid, name, len)；内核按自身 proc 定位，避免引导期 pid 偏差写错进程。 */
#define SYS_SET_PROCTITLE    0x268

#pragma once
#include <sys/types.h>

/* 读取槽 B 当前现值（游戏进程内地址）。 */
uint64_t read_slot_b(pid_t pid);

/* 读取槽 C 当前现值（Leonida 另一校验槽）。 */
uint64_t read_slot_c(pid_t pid);

/* 读取槽 D 当前现值（Leonida 第三挂点）。 */
uint64_t read_slot_d(pid_t pid);

/* 槽 B 是否已挂本插件自己的桩（幂等判定，避免重复投递）。 */
int guard_ours_present(pid_t pid);

/* 自己桩状态：0=在；1=真丢失（非 0 非自己桩）；-1=读不可靠（SDK 失败返 0，进程濒死/地址不可读）。 */
int guard_stub_state(pid_t pid);

/* 槽 B 状态分类：0 native / 1 our stub / 2 leonida / 3 other。 */
int slot_b_kind(pid_t pid);

/* Leonida 是否已在本局注入：B/C/D 任一槽落在其桩段即返回 1。 */
int leonida_present(pid_t pid);

/*
 * 门控：判断 Leonida 是否已就位（含自己桩幂等）。
 * 就绪返回 1；原生跳板 / 第三方占用返回 0。
 */
int leonida_ready(pid_t pid);

/* 轮询等待 Leonida 就绪，超时返回 0，就绪返回 1。 */
int wait_leonida(pid_t pid, int timeout_sec);

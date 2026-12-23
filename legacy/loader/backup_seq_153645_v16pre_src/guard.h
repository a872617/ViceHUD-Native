#pragma once
#include <sys/types.h>

/* 读取槽 B 当前现值（游戏进程内地址）。 */
uint64_t read_slot_b(pid_t pid);

/* 槽 B 是否已挂本插件自己的桩（幂等判定，避免重复投递）。 */
int guard_ours_present(pid_t pid);

/* 槽 B 状态分类：0 native / 1 our stub / 2 leonida / 3 other。 */
int slot_b_kind(pid_t pid);

/*
 * 门控：判断 Leonida 是否已在槽 B 挂桩（含自己桩幂等）。
 * 就绪返回 1；原生跳板 / 第三方占用返回 0。
 */
int leonida_ready(pid_t pid);

/* 轮询等待 Leonida 就绪，超时返回 0，就绪返回 1。 */
int wait_leonida(pid_t pid, int timeout_sec);

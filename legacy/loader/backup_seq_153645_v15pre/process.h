#pragma once
#include <sys/types.h>

/*
 * 枚举内核进程，定位目标游戏 eboot.bin（PPSA38500）。
 * 找到写入 *out_pid，返回 0；未找到返回 -1。
 */
int find_game_pid(pid_t *out_pid);

/* 复查指定 pid 是否仍存活。存活返回 1，否则 0。 */
int pid_alive(pid_t pid);

/* 取自身真实进程 pid（直连 SYS_getpid syscall，避免系统 libc getpid 返回 tid/缓存值）。 */
pid_t self_pid(void);

/* 读 pid 文件，成功返回 pid；文件不存在/解析失败返回 -1。 */
pid_t read_pid_file(const char *path);

/* 把壳自身内核进程名（p_comm）改成独立短名，便于在同名 payload.elf 里识别/结束。
 * pid 必须是已稳定的常驻进程 pid（勿用 elfldr 引导期的临时 pid）。 */
void rename_self_comm(pid_t pid);

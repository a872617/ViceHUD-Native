#pragma once
#include <sys/types.h>

/* 链式：读槽 B 现值并存为 old（链回上一插件桩）。返回保存的 old 值。 */
uint64_t hook_chain_save(pid_t pid);

/*
 * 安装字幕 hook（挂点 A/B）。
 * 链式：先保存 old，再把槽指向自己的桩。
 * 内层桩机器码落地（游戏进程内映射/搬运）为待补环节，见 hook.c TODO。
 * 成功返回 0。
 */
int hook_install(pid_t pid);

/* 卸载：还原槽 B 为 old，清理挂点 A。 */
void hook_uninstall(pid_t pid, uint64_t old);

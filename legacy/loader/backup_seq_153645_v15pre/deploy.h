#pragma once
#include <sys/types.h>

/*
 * 经本机 elfldr(127.0.0.1:9021) 把内嵌真机 cf4c 镜像裸流推送加载。
 * 成功返回 0，失败返回 -1。
 */
int deploy_cf4c(pid_t pid);

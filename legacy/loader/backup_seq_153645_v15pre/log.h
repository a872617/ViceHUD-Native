#pragma once

/* 打开常驻壳日志文件（追加），初始化文件日志。 */
void log_init(void);

/* 带时间戳写一行日志并 flush。 */
void loader_log(const char *fmt, ...);

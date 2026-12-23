#pragma once

/* 启动时一次：带署名通知卡片。 */
void notify_startup(void);

/* 每局新投递：无署名通知卡片（兜底重投不弹）。 */
void notify_ready(void);

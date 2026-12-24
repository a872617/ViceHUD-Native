#pragma once

/*
 * 常驻壳内置网页配置服务：后台线程监听 WEB_PORT，浏览器读写 CONFIG_INI_PATH。
 * 壳只做 ini 键值透传 + JSON 编解码；类型/范围校验由业务 ViceConfig 加载时兜底。
 * 成功返回 0，失败返回 -1。
 */
int web_server_start(void);

/* 网页触发停止：标记请求，主循环退出前回收业务并清理 pid 文件。 */
void web_request_stop(void);
int  web_stop_pending(void);

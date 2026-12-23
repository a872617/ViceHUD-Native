#include "config.h"
#include "notify.h"
#include "log.h"

#include <stdio.h>
#include <string.h>

/* 旧版纯文本系统通知（sceKernelSendNotificationRequest），布局对照真机
 * /data/gta6/notify.elf：pad[45] / message[3075] / size 3120。 */
typedef struct notify_request {
    char  pad[45];
    char  message[3075];
} notify_request_t;

int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

static void
notify_send(const char *body, const char *tag) {
    notify_request_t req;
    int rc;

    bzero(&req, sizeof(req));
    snprintf(req.message, sizeof(req.message), "%s", body);
    rc = sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
    loader_log("notify: %s rc=%d\n", tag, rc);
}

/* 壳启动瞬间：带署名，全生命周期只弹一次。 */
void
notify_startup(void) {
    notify_send(NOTIFY_STARTUP, "startup");
}

/* 每局新投递：无署名；兜底重投不调用本函数。 */
void
notify_ready(void) {
    notify_send(NOTIFY_READY, "ready");
}

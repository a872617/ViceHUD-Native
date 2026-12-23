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

void
notify_signature(void) {
    notify_request_t req;
    int rc;

    bzero(&req, sizeof(req));
    snprintf(req.message, sizeof(req.message), "%s", NOTIFY_BODY);
    rc = sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
    loader_log("notify: sceKernelSendNotificationRequest rc=%d\n", rc);
}

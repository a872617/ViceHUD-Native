#include "config.h"
#include "notify.h"
#include "log.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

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

/* 取本机出口 IPv4（UDP 连外部地址后 getsockname，不实际发包）。 */
static void
get_local_ip(char *buf, size_t len) {
    int s;
    struct sockaddr_in out, me;
    socklen_t mlen = sizeof(me);

    buf[0] = 0;
    s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return;

    memset(&out, 0, sizeof(out));
    out.sin_family = AF_INET;
    out.sin_port = htons(80);
    out.sin_addr.s_addr = htonl(0x08080808u); /* 8.8.8.8，仅用于选定出口网卡 */

    if (connect(s, (struct sockaddr *)&out, sizeof(out)) == 0 &&
        getsockname(s, (struct sockaddr *)&me, &mlen) == 0) {
        inet_ntop(AF_INET, &me.sin_addr, buf, len);
    }
    close(s);
}

/* 壳启动瞬间：先发署名卡，再单独补一张出处/网页地址卡；全生命周期只弹一次。 */
void
notify_startup(void) {
    char msg[320];
    char ip[32];

    notify_send(NOTIFY_STARTUP, "startup");

    get_local_ip(ip, sizeof(ip));
    snprintf(msg, sizeof(msg), "%s%s:%d", NOTIFY_SOURCE_PREFIX,
             ip[0] ? ip : "127.0.0.1", WEB_PORT);
    notify_send(msg, "source");
}

/* 每局新投递：无署名；兜底重投不调用本函数。 */
void
notify_ready(void) {
    notify_send(NOTIFY_READY, "ready");
}

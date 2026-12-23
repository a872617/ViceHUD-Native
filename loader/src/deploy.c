#include "config.h"
#include "deploy.h"
#include "log.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

/* 内嵌真机 cf4c 镜像（data/cf4c_blob.o，objcopy 生成）。 */
extern const uint8_t _binary_data_cf4c_bin_start[];
extern const uint8_t _binary_data_cf4c_bin_end[];

int
deploy_cf4c(pid_t pid) {
    const uint8_t *base = _binary_data_cf4c_bin_start;
    size_t total = (size_t)(_binary_data_cf4c_bin_end - _binary_data_cf4c_bin_start);

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        loader_log("deploy: socket failed (pid=%d)\n", pid);
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(DEPLOY_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (connect(sock, (const struct sockaddr *)&addr, sizeof(addr))) {
        loader_log("deploy: connect 127.0.0.1:%d failed (pid=%d)\n",
             DEPLOY_PORT, pid);
        close(sock);
        return -1;
    }

    size_t sent = 0;
    while (sent < total) {
        size_t chunk = total - sent;
        if (chunk > DEPLOY_CHUNK) {
            chunk = DEPLOY_CHUNK;
        }
        ssize_t n = write(sock, base + sent, chunk);
        if (n <= 0) {
            loader_log("deploy: write failed at %zu/%zu (pid=%d)\n",
                 sent, total, pid);
            close(sock);
            return -1;
        }
        sent += (size_t)n;
    }

    close(sock);
    loader_log("deploy: cf4c pushed %zu B to elfldr:%d (pid=%d)\n",
         total, DEPLOY_PORT, pid);
    return 0;
}

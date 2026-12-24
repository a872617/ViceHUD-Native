#include "config.h"
#include "webserver.h"
#include "log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

/* 内嵌设置页（data/web_page.html，objcopy 生成）。 */
extern const uint8_t _binary_data_web_page_html_start[];
extern const uint8_t _binary_data_web_page_html_end[];

#define MAX_KV 64
typedef struct { char key[48]; char val[160]; } KV;
static KV g_kv[MAX_KV];
static int g_nkv = 0;

/* 网页停止请求：webserver 线程置位，主循环轮询到后退出常驻壳。 */
static volatile sig_atomic_t g_stop_requested = 0;

void web_request_stop(void) { g_stop_requested = 1; }
int  web_stop_pending(void) { return g_stop_requested != 0; }

/* ---------- ini 键值透传 ---------- */

static void trim(char *s) {
    char *a = s;
    while (*a == ' ' || *a == '\t') ++a;
    char *b = a + strlen(a);
    while (b > a && (b[-1] == ' ' || b[-1] == '\t' || b[-1] == '\r' || b[-1] == '\n')) --b;
    *b = 0;
    if (a != s) memmove(s, a, b - a + 1);
}

static KV *kv_find(const char *key) {
    for (int i = 0; i < g_nkv; ++i)
        if (strcmp(g_kv[i].key, key) == 0) return &g_kv[i];
    return NULL;
}

static void kv_set(const char *key, const char *val) {
    KV *e = kv_find(key);
    if (!e) {
        if (g_nkv >= MAX_KV) return;
        e = &g_kv[g_nkv++];
        strncpy(e->key, key, sizeof(e->key) - 1);
        e->key[sizeof(e->key) - 1] = 0;
    }
    strncpy(e->val, val, sizeof(e->val) - 1);
    e->val[sizeof(e->val) - 1] = 0;
}

static void ini_load(void) {
    g_nkv = 0;
    FILE *f = fopen(CONFIG_INI_PATH, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        trim(line);
        if (!*line) continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = line, *v = eq + 1;
        trim(k); trim(v);
        if (*k) kv_set(k, v);
    }
    fclose(f);
}

static void ini_save(void) {
    FILE *f = fopen(CONFIG_INI_PATH, "w");
    if (!f) return;
    for (int i = 0; i < g_nkv; ++i)
        fprintf(f, "%s=%s\n", g_kv[i].key, g_kv[i].val);
    fclose(f);
}

/* ---------- JSON 极简编解码 ---------- */

static void json_esc(const char *in, char *out, size_t cap) {
    size_t o = 0;
    for (const char *p = in; *p && o + 2 < cap; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c == '"' || c == '\\') { out[o++] = '\\'; out[o++] = c; }
        else if (c == '\n') { out[o++] = '\\'; out[o++] = 'n'; }
        else if (c < 0x20) { o += (size_t)snprintf(out + o, cap - o, "\\u%04x", c); }
        else out[o++] = c;
    }
    out[o] = 0;
}

/* 把当前 ini 表序列化为 JSON 对象，返回 malloc 缓冲。 */
static char *json_dump_config(void) {
    size_t cap = 256 + g_nkv * 220;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    size_t o = 0;
    o += (size_t)snprintf(buf + o, cap - o, "{");
    for (int i = 0; i < g_nkv; ++i) {
        char ek[160], ev[160];
        json_esc(g_kv[i].key, ek, sizeof(ek));
        json_esc(g_kv[i].val, ev, sizeof(ev));
        o += (size_t)snprintf(buf + o, cap - o, "%s\"%s\":\"%s\"", i ? "," : "", ek, ev);
    }
    o += (size_t)snprintf(buf + o, cap - o, "}");
    return buf;
}

/* 从 JSON 对象 body 中取出 key:value 对，写回 ini 表。数字/布尔/字符串均按字符串透传。 */
static void json_apply_body(const char *body) {
    const char *p = body;
    while (*p) {
        p = strchr(p, '"');
        if (!p) break;
        ++p;
        char key[48]; size_t kl = 0;
        while (*p && *p != '"' && kl < sizeof(key) - 1) key[kl++] = *p++;
        key[kl] = 0;
        if (*p != '"') break;
        ++p;
        p = strchr(p, ':');
        if (!p) break;
        ++p;
        while (*p == ' ' || *p == '\t') ++p;
        char val[160]; size_t vl = 0;
        if (*p == '"') {
            ++p;
            while (*p && *p != '"' && vl < sizeof(val) - 1) {
                if (*p == '\\' && p[1]) { ++p; val[vl++] = *p++; }
                else val[vl++] = *p++;
            }
            if (*p == '"') ++p;
        } else {
            while (*p && *p != ',' && *p != '}' && vl < sizeof(val) - 1) val[vl++] = *p++;
            trim(val);
        }
        val[vl] = 0;
        if (*key) kv_set(key, val);
    }
}

/* ---------- HTTP 收发 ---------- */

static int send_all(int fd, const char *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = write(fd, buf + sent, len - sent);
        if (n <= 0) return -1;
        sent += (size_t)n;
    }
    return 0;
}

static void http_reply(int fd, int code, const char *ctype, const char *body, size_t blen) {
    char head[256];
    const char *status = code == 200 ? "OK" : (code == 404 ? "Not Found" : "Bad Request");
    int hlen = snprintf(head, sizeof(head),
        "HTTP/1.1 %d %s\r\nContent-Type: %s; charset=utf-8\r\nContent-Length: %zu\r\nConnection: close\r\nCache-Control: no-cache, no-store, must-revalidate\r\nPragma: no-cache\r\nAccess-Control-Allow-Origin: *\r\n\r\n",
        code, status, ctype, blen);
    send_all(fd, head, (size_t)hlen);
    if (body && blen) send_all(fd, body, blen);
}

static void handle_client(int fd) {
    char req[WEB_RECV_BUF];
    size_t rlen = 0;
    /* 读到头部结束 \r\n\r\n */
    for (int i = 0; i < 40; ++i) {
        ssize_t n = read(fd, req + rlen, sizeof(req) - 1 - rlen);
        if (n <= 0) break;
        rlen += (size_t)n;
        req[rlen] = 0;
        if (strstr(req, "\r\n\r\n")) break;
    }
    if (!rlen) return;

    char method[16] = {0}, path[128] = {0};
    if (sscanf(req, "%15s %127s", method, path) < 2) return;

    long content_len = 0;
    const char *cl = strstr(req, "Content-Length:");
    if (cl) content_len = strtol(cl + 15, NULL, 10);

    /* 读取 body（如有） */
    char body[WEB_RECV_BUF] = {0};
    if (content_len > 0 && content_len < (long)sizeof(body)) {
        const char *hdr_end = strstr(req, "\r\n\r\n");
        size_t hdr_len = hdr_end ? (size_t)(hdr_end - req + 4) : rlen;
        size_t have = rlen > hdr_len ? rlen - hdr_len : 0;
        memcpy(body, req + hdr_len, have);
        while ((long)strlen(body) < content_len) {
            ssize_t n = read(fd, body + strlen(body), sizeof(body) - 1 - strlen(body));
            if (n <= 0) break;
        }
    }

    ini_load();

    if (strcmp(method, "GET") == 0 && (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0)) {
        size_t plen = (size_t)(_binary_data_web_page_html_end - _binary_data_web_page_html_start);
        http_reply(fd, 200, "text/html", (const char *)_binary_data_web_page_html_start, plen);
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/api/config") == 0) {
        char *json = json_dump_config();
        if (json) { http_reply(fd, 200, "application/json", json, strlen(json)); free(json); }
        else http_reply(fd, 500, "application/json", "{\"ok\":false}", 15);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/config") == 0) {
        json_apply_body(body);
        ini_save();
        http_reply(fd, 200, "application/json", "{\"ok\":true}", 11);
        loader_log("web: config saved via browser (%d keys)\n", g_nkv);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/stop") == 0) {
        web_request_stop();
        http_reply(fd, 200, "application/json", "{\"ok\":true}", 11);
        loader_log("web: stop requested via browser, shutting down.\n");
    } else {
        http_reply(fd, 404, "text/plain", "not found", 9);
    }
}

static void *server_thread(void *arg) {
    (void)arg;
    int lsn = socket(AF_INET, SOCK_STREAM, 0);
    if (lsn < 0) { loader_log("web: socket failed\n"); return NULL; }

    int yes = 1;
    setsockopt(lsn, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(WEB_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(lsn, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        loader_log("web: bind :%d failed\n", WEB_PORT);
        close(lsn);
        return NULL;
    }
    if (listen(lsn, 8) < 0) {
        loader_log("web: listen failed\n");
        close(lsn);
        return NULL;
    }

    loader_log("web: config server listening on :%d\n", WEB_PORT);
    for (;;) {
        int c = accept(lsn, NULL, NULL);
        if (c < 0) continue;
        handle_client(c);
        close(c);
    }
}

int web_server_start(void) {
    pthread_t t;
    if (pthread_create(&t, NULL, server_thread, NULL) != 0) {
        loader_log("web: pthread_create failed\n");
        return -1;
    }
    pthread_detach(t);
    return 0;
}

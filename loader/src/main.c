#include "config.h"
#include "process.h"
#include "notify.h"
#include "guard.h"
#include "deploy.h"
#include "log.h"
#include "webserver.h"

#include <stdio.h>
#include <unistd.h>

static int
stop_requested(void) {
    return access(STOP_PATH, F_OK) == 0;
}

/* 把自身 pid 落盘到指定路径（壳用 loader.pid；业务 pid 文件由业务自写，不占用）。 */
static void
write_pid_file(const char *path, pid_t self) {
    FILE *f = fopen(path, "w");
    if (f) {
        fprintf(f, "%d\n", (int)self);
        fclose(f);
    }
}

/* 心跳里每 N 拍兜底重写一次 p_comm（当前为 disabled 桩，保留周期钩子）。 */
#define RENAME_REFRESH_TICKS  30

int
main(void) {
    log_init();
    pid_t self = self_pid();

    /* 单实例去重：旧壳进程仍存活则本实例直接退出，避免重复 boot 多个壳。 */
    pid_t old = read_pid_file(LOADER_PID_PATH);
    if (old > 0 && old != self && pid_alive(old)) {
        loader_log("another loader alive pid=%d, this boot pid=%d exits.\n",
                   (int)old, (int)self);
        return 0;
    }

    write_pid_file(LOADER_PID_PATH, self);
    rename_self_comm(self);
    loader_log("GTA6 subtitle enhancement loader starting %s (pid=%d, by 鱼加面)\n",
               VICE_VERSION, (int)self);

    /* 后台网页配置服务：浏览器访问 真机IP:WEB_PORT 读写 config.ini。 */
    web_server_start();

    /* 启动瞬间：带署名通知，全生命周期只弹一次。 */
    notify_startup();

    int rename_ticks = 0;

    for (;;) {
        /* 网页触发停止：退出常驻壳，退出前统一回收业务并清 pid 文件。 */
        if (web_stop_pending()) {
            loader_log("web stop requested, loader shutting down.\n");
            break;
        }

        pid_t pid = 0;

        if (stop_requested()) {
            loader_log("stop sentinel present, loader idle.\n");
            sleep(POLL_INTERVAL_SEC);
            continue;
        }

        /* 1. 定位游戏进程。 */
        if (find_game_pid(&pid)) {
            loader_log("game not found, poll in %ds.\n", POLL_INTERVAL_SEC);
            sleep(POLL_INTERVAL_SEC);
            continue;
        }
        loader_log("game pid=%d located.\n", pid);

        /* 2. 门控：等待 Leonida 先挂钩（B/C/D 槽桩段），再整包投递，保证
         *    字幕桩接在 Leonida 桩之后成链。窗口内槽位原生则持续等待不抢槽；
         *    超时仍判原生视为本局没开 Leonida，按兜底放行；第三方占用则 defer。 */
#if GUARD_REQUIRE_LEONIDA
        if (!wait_leonida(pid, LEONIDA_WAIT_SEC)) {
            /* 等待期间游戏已退出：回环重新定位，不对死 pid 投递。 */
            if (!pid_alive(pid)) {
                loader_log("game pid=%d gone during guard, re-loop.\n", pid);
                sleep(POLL_INTERVAL_SEC);
                continue;
            }
            int kind = slot_b_kind(pid);
            if (kind == 0) {
                /* 原生跳板：长窗口内未探测到 Leonida，本局未启用。 */
#if LEONIDA_FALLBACK_PROCEED
                loader_log("leonida absent after %ds (slot native), fallback proceed without chain.\n",
                           LEONIDA_WAIT_SEC);
#else
                loader_log("leonida absent after %ds (slot native), strict defer.\n", LEONIDA_WAIT_SEC);
                sleep(POLL_INTERVAL_SEC);
                continue;
#endif
            } else {
                /* 第三方占用 B 槽：保守不抢，下一轮再看。 */
                loader_log("slotB held by third-party (kind=%d), defer this round.\n", kind);
                sleep(POLL_INTERVAL_SEC);
                continue;
            }
        } else {
            loader_log("leonida ready, proceeding.\n");
        }
#endif

        /* 3. 幂等：自己桩已在则不重复投递、不重复弹通知。 */
        if (guard_ours_present(pid)) {
            loader_log("our stub already present on pid=%d, watch only.\n", pid);
        } else {
            /* 投递前兜底：清掉上一局残留业务，避免它抢先挂 B 槽。 */
            reap_business(pid, self);

            /* 投递前二次复核：门控等待期间游戏可能已退出，不对濒死进程投递镜像。 */
            if (!pid_alive(pid)) {
                loader_log("game pid=%d gone before deploy, re-loop.\n", pid);
                sleep(POLL_INTERVAL_SEC);
                continue;
            }

            if (deploy_cf4c(pid)) {
                loader_log("deploy failed for pid=%d, retry.\n", pid);
                sleep(POLL_INTERVAL_SEC);
                continue;
            }

            /* 每局新投递：无署名通知（兜底重投不重复弹）。 */
            notify_ready();
            loader_log("ready toast sent; cf4c deployed on pid=%d.\n", pid);
        }

        /* 4. 心跳常驻：盯本局直到退出；低频存活日志；桩丢失兜底重投。 */
        int beat = 0;
        int lost = 0;
        loader_log("game pid=%d: watching until close.\n", pid);
        while (pid_alive(pid) && !stop_requested() && !web_stop_pending()) {
            sleep(HEARTBEAT_SEC);
            beat++;

            if (++rename_ticks >= RENAME_REFRESH_TICKS) {
                rename_ticks = 0;
                rename_self_comm(self_pid());
            }

            if (beat % (HEARTBEAT_LOG_SEC / HEARTBEAT_SEC) == 0) {
                loader_log("heartbeat pid=%d alive (%d beats).\n", pid, beat);
            }

#if REDEPLOY_ON_STUB_LOST
            int state = guard_stub_state(pid);
            if (state < 0) {
                /* 读槽不可靠（getlong 失败/空返 0）：不判丢失，也不重置计数，下一拍复核。 */
            } else if (state == 1) {
                lost++;
                if (lost >= REDEPLOY_CONFIRM_TICKS) {
                    /* 投递前二次复核：进程已退出则不投，避免对濒死进程投递镜像触发 panic。 */
                    if (!pid_alive(pid)) {
                        loader_log("pid=%d gone before redeploy, skip.\n", pid);
                        break;
                    }
                    loader_log("our stub missing x%d on pid=%d, redeploy once (no toast).\n",
                               lost, pid);
                    deploy_cf4c(pid);
                    lost = 0;
                }
            } else {
                lost = 0;
            }
#endif
        }

        /* 5. 游戏退出，回收本局业务，再回环等待下一局。 */
        loader_log("game pid=%d exited, looping.\n", pid);
        reap_business(pid, self);
        if (web_stop_pending()) break;
        sleep(POLL_INTERVAL_SEC);
    }

    /* 退出前：二次回收残留业务（壳轮询退出前可能重投一次），再清两个 pid 文件，
     * 避免下次注入被单实例去重按旧 pid 误判。 */
    reap_business(0, self);
    sleep(1);
    reap_business(0, self);
    remove(PID_PATH);
    remove(LOADER_PID_PATH);
    loader_log("loader stopped, pid files cleaned.\n");

    return 0;
}

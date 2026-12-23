#include "config.h"
#include "process.h"
#include "notify.h"
#include "guard.h"
#include "deploy.h"
#include "log.h"

#include <stdio.h>
#include <unistd.h>

static int
stop_requested(void) {
    return access(STOP_PATH, F_OK) == 0;
}

/* 把自身 pid 落盘，便于在 pldmgr 一堆同名 payload.elf 里精确定位并结束本壳。
 * 返回此时已稳定的常驻进程 pid。 */
static pid_t
write_pid_file(void) {
    pid_t self = self_pid();
    FILE *f = fopen(PID_PATH, "w");
    if (f) {
        fprintf(f, "%d\n", (int)self);
        fclose(f);
    }
    return self;
}

/* 心跳里每 N 拍兜底重写一次 p_comm，防止被覆盖 / 引导期 pid 残留。 */
#define RENAME_REFRESH_TICKS  30

int
main(void) {
    log_init();
    /* 先落盘 pid（触发 getpid 刷新到常驻进程），再用该常驻 pid 改名。 */
    pid_t self = write_pid_file();
    rename_self_comm(self);
    loader_log("GTA6 subtitle enhancement loader starting (pid=%d, by 鱼加面)\n",
               (int)self);

    int rename_ticks = 0;

    for (;;) {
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

        /* 2. 门控：等待 Leonida 先挂桩（顺序链式兼容）。 */
#if GUARD_REQUIRE_LEONIDA
        if (!wait_leonida(pid, LEONIDA_WAIT_SEC)) {
            loader_log("leonida not ready within %ds, defer.\n", LEONIDA_WAIT_SEC);
            sleep(POLL_INTERVAL_SEC);
            continue;
        }
        loader_log("leonida ready, proceeding.\n");
#endif

        /* 3. 幂等：自己桩已在则不重复投递、不重复弹通知。 */
        if (guard_ours_present(pid)) {
            loader_log("our stub already present on pid=%d, skip redeploy/notify.\n", pid);
        } else {
            /* 经本机 elfldr 9021 投递真机 cf4c 镜像。 */
            if (deploy_cf4c(pid)) {
                loader_log("deploy failed for pid=%d, retry.\n", pid);
                sleep(POLL_INTERVAL_SEC);
                continue;
            }

            /* 弹署名纯文本通知（本次新投递一次）。 */
            notify_signature();
            loader_log("signature toast sent; cf4c deployed on pid=%d.\n", pid);
        }

        /* 5. 心跳常驻：监控游戏退出 / stop 哨兵；周期兜底重写进程名。 */
        while (pid_alive(pid) && !stop_requested()) {
            sleep(HEARTBEAT_SEC);
            if (++rename_ticks >= RENAME_REFRESH_TICKS) {
                rename_ticks = 0;
                rename_self_comm(self_pid());
            }
        }

        /* 6. 游戏退出，回环等待下一局。 */
        loader_log("game pid=%d exited, looping.\n", pid);
        sleep(POLL_INTERVAL_SEC);
    }

    return 0;
}

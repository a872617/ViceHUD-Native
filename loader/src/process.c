#include "config.h"
#include "process.h"
#include "log.h"

#include <sys/types.h>
#include <sys/proc.h>
#include <sys/user.h>
#include <sys/sysctl.h>
#include <sys/syscall.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

#include <ps5/kernel.h>

extern long __crt_syscall(long sysno, ...);

pid_t
self_pid(void) {
    return (pid_t)__crt_syscall(SYS_getpid);
}

pid_t
read_pid_file(const char *path) {
    FILE *f = fopen(path, "r");
    int v = -1;
    if (!f) {
        return -1;
    }
    if (fscanf(f, "%d", &v) != 1) {
        v = -1;
    }
    fclose(f);
    return (pid_t)v;
}

typedef struct app_info {
    uint32_t app_id;
    uint64_t unknown1;
    uint32_t app_type;
    char     title_id[10];
    char     unknown2[0x3c];
} app_info_t;

int sceKernelGetAppInfo(pid_t pid, app_info_t *info);

/* 范本壳：AppInfo 失败不跳过进程；title 用尾段 strstr，comm 用 strstr 子串。 */
static int
pid_matches_game(pid_t pid, const char *comm, int *appinfo_rc) {
    app_info_t info;
    int rc;

    memset(&info, 0, sizeof(info));
    rc = sceKernelGetAppInfo(pid, &info);
    *appinfo_rc = rc;

    if (!comm || !strstr(comm, GAME_PROC_COMM)) {
        return 0;
    }
    /* AppInfo 可取时再核对 title 尾段；取不到则不阻断（仅靠 comm 命中）。 */
    if (!rc && !strstr(info.title_id, GAME_TITLE_TAIL)) {
        return 0;
    }
    return 1;
}

int
find_game_pid(pid_t *out_pid) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t buf_size = 0;
    void *buf = NULL;

    if (sysctl(mib, 4, NULL, &buf_size, NULL, 0)) {
        loader_log("find_game: sysctl size query failed.\n");
        return -1;
    }
    if (!(buf = malloc(buf_size))) {
        return -1;
    }
    if (sysctl(mib, 4, buf, &buf_size, NULL, 0)) {
        free(buf);
        loader_log("find_game: sysctl query failed.\n");
        return -1;
    }

    int found = -1;
    for (char *ptr = buf; ptr < (char *)(buf + buf_size);) {
        struct kinfo_proc *ki = (struct kinfo_proc *)ptr;
        ptr += ki->ki_structsize;

        int rc = -1;
        if (pid_matches_game(ki->ki_pid, ki->ki_comm, &rc)) {
            loader_log("find_game: matched pid=%d comm='%s' appinfo_rc=%d.\n",
                       ki->ki_pid, ki->ki_comm, rc);
            *out_pid = ki->ki_pid;
            found = 0;
            break;
        }

        /* 调试：记录名字像游戏的进程，便于定位枚举/权限问题。 */
        if (strstr(ki->ki_comm, "eboot")) {
            loader_log("find_game: eboot-like pid=%d comm='%s' appinfo_rc=%d.\n",
                       ki->ki_pid, ki->ki_comm, rc);
        }
    }

    free(buf);
    return found;
}

int
pid_alive(pid_t pid) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t buf_size = 0;
    void *buf = NULL;
    int alive = 0;

    if (sysctl(mib, 4, NULL, &buf_size, NULL, 0) || !(buf = malloc(buf_size))) {
        return 0;
    }
    if (sysctl(mib, 4, buf, &buf_size, NULL, 0)) {
        free(buf);
        return 0;
    }

    for (char *ptr = buf; ptr < (char *)(buf + buf_size);) {
        struct kinfo_proc *ki = (struct kinfo_proc *)ptr;
        ptr += ki->ki_structsize;
        if (ki->ki_pid == pid) {
            alive = 1;
            break;
        }
    }

    free(buf);
    return alive;
}

static long
sys_kill(pid_t pid, int sig) {
    return __crt_syscall(SYS_kill, (long)pid, (long)sig);
}

void
reap_business(pid_t game_pid, pid_t self) {
    pid_t bp = read_pid_file(PID_PATH);
    if (bp <= 0) {
        loader_log("reap: no business pid file, skip.\n");
        return;
    }
    if (bp == self) {
        loader_log("reap: business pid=%d equals self, skip.\n", (int)bp);
        return;
    }
    if (bp == game_pid) {
        loader_log("reap: business pid=%d equals game pid, skip.\n", (int)bp);
        return;
    }
    if (!pid_alive(bp)) {
        loader_log("reap: business pid=%d already exited.\n", (int)bp);
        return;
    }

    long rc = sys_kill(bp, SIGTERM);
    loader_log("reap: SIGTERM business pid=%d rc=%ld.\n", (int)bp, rc);
    sleep(1);
    if (pid_alive(bp)) {
        rc = sys_kill(bp, SIGKILL);
        loader_log("reap: SIGKILL business pid=%d rc=%ld.\n", (int)bp, rc);
        sleep(1);
    }
    if (pid_alive(bp)) {
        loader_log("reap: business pid=%d still alive after kill.\n", (int)bp);
    } else {
        loader_log("reap: business pid=%d gone.\n", (int)bp);
    }
}

void
rename_self_comm(pid_t pid) {
    /* 平台限制：被劫持进程模型下 main 内 getpid 恒与真实常驻 pid 差 1，
     * 手写内核 p_comm 会定位到错误 proc，有误伤其他 daemon comm 的风险；
     * 0x268 运行时 setname 也未落到常驻进程。故不再写内核 comm。
     * 进程识别兜底：pid 文件 vicehud.pid + pldmgr 槽位中文名 + loader.log。 */
    loader_log("comm rename disabled (platform pid drift); identify via pid file, pid=%d.\n",
               (int)pid);
}

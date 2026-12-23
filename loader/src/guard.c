#include "config.h"
#include "guard.h"
#include "process.h"
#include "log.h"

#include <unistd.h>
#include <ps5/kernel.h>

static uint64_t
read_slot(pid_t pid, uint64_t addr) {
    return kernel_proc_getlong(pid, (intptr_t)addr);
}

uint64_t
read_slot_b(pid_t pid) {
    return read_slot(pid, HOOK_B_SLOT);
}

uint64_t
read_slot_c(pid_t pid) {
    return read_slot(pid, HOOK_C_SLOT);
}

uint64_t
read_slot_d(pid_t pid) {
    return read_slot(pid, HOOK_D_SLOT);
}

static int
in_leonida_range(uint64_t v) {
    return v >= LEONIDA_STUB_LO && v <= LEONIDA_STUB_HI;
}

/* 槽 B 状态分类：0 native / 1 our stub / 2 leonida / 3 other。 */
int
slot_b_kind(pid_t pid) {
    uint64_t val = read_slot_b(pid);

    if (val == NATIVE_TRAMP_B) {
        return 0;
    }
    if (val == HOOK_B_STUB) {
        return 1;
    }
    if (in_leonida_range(val)) {
        return 2;
    }
    return 3;
}

/* Leonida 是否已在本局注入：B 槽落入其桩段 0x9200... 即判定就位。
 * 就绪以 B 槽为准（业务 install 读 B 存 old 接链）；C/D 仅作旁证记录。
 * 真机观测 Leonida 同批挂 B=0xa6caff0、C=0xa7df5a0、D=0xa7ea780，桩均在 0x920043xxxx 段。 */
int
leonida_present(pid_t pid) {
    return in_leonida_range(read_slot_b(pid));
}

int
guard_ours_present(pid_t pid) {
    return read_slot_b(pid) == HOOK_B_STUB;
}

/* 自己桩状态：0=在；1=真丢失；-1=读不可靠（getlong 失败/空返 0，濒死进程不计丢失）。 */
int
guard_stub_state(pid_t pid) {
    uint64_t val = read_slot_b(pid);
    if (val == HOOK_B_STUB) {
        return 0;
    }
    if (val == 0) {
        return -1;
    }
    return 1;
}

int
leonida_ready(pid_t pid) {
    if (guard_ours_present(pid)) {
        loader_log("guard: slotB=0x%lx our stub already present.\n",
                   read_slot_b(pid));
        return 1;
    }
    if (leonida_present(pid)) {
        loader_log("guard: leonida ready (B=0x%lx C=0x%lx D=0x%lx).\n",
                   read_slot_b(pid), read_slot_c(pid), read_slot_d(pid));
        return 1;
    }

    /* 未就绪：third-party 占用需立刻记录（要 defer 不抢）；原生等待不在此打日志，由轮询降频记录。 */
    if (slot_b_kind(pid) == 3) {
        loader_log("guard: slotB=0x%lx third-party, defer; C=0x%lx D=0x%lx.\n",
                   read_slot_b(pid), read_slot_c(pid), read_slot_d(pid));
    }
    return 0;
}

int
wait_leonida(pid_t pid, int timeout_sec) {
    int waited = 0;
    int last_log = -1;
    while (waited < timeout_sec) {
        /* 游戏已退出：中止等待，交回主循环重新定位下一局。 */
        if (!pid_alive(pid)) {
            loader_log("guard: game pid=%d exited while waiting leonida, abort.\n", (int)pid);
            return 0;
        }
        if (leonida_ready(pid)) {
            /* 就位缓冲：让 Leonida 的 GFx 叠层挂钩稳定装好，再复核槽位未回滚/被抢。 */
            sleep(LEONIDA_SETTLE_SEC);
            if (!pid_alive(pid)) {
                loader_log("guard: game pid=%d exited during settle, abort.\n", (int)pid);
                return 0;
            }
            if (leonida_ready(pid)) {
                loader_log("guard: leonida stable after %ds settle.\n", LEONIDA_SETTLE_SEC);
                return 1;
            }
            loader_log("guard: slot changed during settle, keep waiting.\n");
        }
        /* 原生等待：每 5s 记录一次槽位摘要，避免每秒刷屏。 */
        if (waited - last_log >= 5 || waited == 0) {
            last_log = waited;
            loader_log("guard: waiting leonida %ds/%ds (B=0x%lx C=0x%lx D=0x%lx).\n",
                       waited, timeout_sec,
                       read_slot_b(pid), read_slot_c(pid), read_slot_d(pid));
        }
        sleep(HEARTBEAT_SEC);
        waited += HEARTBEAT_SEC;
    }
    /* 窗口内未探测到 Leonida 痕迹：视为本局未开 Leonida，是否兜底投递由 main 分流。 */
    loader_log("guard: timeout %ds, leonida not seen (B=0x%lx C=0x%lx D=0x%lx).\n",
               timeout_sec, read_slot_b(pid), read_slot_c(pid), read_slot_d(pid));
    return 0;
}

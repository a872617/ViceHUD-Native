#include "config.h"
#include "guard.h"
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

/* Leonida 是否已在本局注入：B 或 C 任一槽落在其桩段 0x9200... 即判定就位。
 * （真机观测 Leonida 同时挂 B=0xa6caff0 与 C=0xa7df5a0，桩均在 0x920043xxxx 段。） */
int
leonida_present(pid_t pid) {
    return in_leonida_range(read_slot_b(pid)) ||
           in_leonida_range(read_slot_c(pid));
}

int
guard_ours_present(pid_t pid) {
    return read_slot_b(pid) == HOOK_B_STUB;
}

int
leonida_ready(pid_t pid) {
    if (guard_ours_present(pid)) {
        loader_log("guard: slotB=0x%lx our stub already present.\n",
                   read_slot_b(pid));
        return 1;
    }
    if (leonida_present(pid)) {
        loader_log("guard: leonida ready (B=0x%lx C=0x%lx).\n",
                   read_slot_b(pid), read_slot_c(pid));
        return 1;
    }

    uint64_t b = read_slot_b(pid);
    uint64_t c = read_slot_c(pid);
    if (slot_b_kind(pid) == 3) {
        loader_log("guard: slotB=0x%lx third-party, defer; slotC=0x%lx.\n", b, c);
    } else {
        loader_log("guard: slotB=0x%lx native, waiting; slotC=0x%lx.\n", b, c);
    }
    return 0;
}

int
wait_leonida(pid_t pid, int timeout_sec) {
    int waited = 0;
    while (waited < timeout_sec) {
        if (leonida_ready(pid)) {
            return 1;
        }
        sleep(HEARTBEAT_SEC);
        waited += HEARTBEAT_SEC;
    }
    /* 短窗口内未探测到 Leonida 痕迹：视为本局未开 Leonida，是否兜底投递由 main 分流。 */
    loader_log("guard: timeout %ds, leonida not seen this window (B=0x%lx C=0x%lx).\n",
               timeout_sec, read_slot_b(pid), read_slot_c(pid));
    return 0;
}

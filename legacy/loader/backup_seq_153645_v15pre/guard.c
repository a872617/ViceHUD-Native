#include "config.h"
#include "guard.h"
#include "log.h"

#include <unistd.h>
#include <ps5/kernel.h>

uint64_t
read_slot_b(pid_t pid) {
    return kernel_proc_getlong(pid, (intptr_t)HOOK_B_SLOT);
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
    if (val >= LEONIDA_STUB_LO && val <= LEONIDA_STUB_HI) {
        return 2;
    }
    return 3;
}

int
leonida_ready(pid_t pid) {
    uint64_t val = read_slot_b(pid);
    int kind = slot_b_kind(pid);

    if (kind == 1) {
        loader_log("guard: slotB=0x%lx our stub already present.\n", val);
        return 1;
    }
    if (kind == 2) {
        loader_log("guard: slotB=0x%lx leonida ready.\n", val);
        return 1;
    }
    if (kind == 0) {
        loader_log("guard: slotB=0x%lx native, waiting.\n", val);
    } else {
        loader_log("guard: slotB=0x%lx unknown third-party, defer.\n", val);
    }
    return 0;
}

int
guard_ours_present(pid_t pid) {
    return read_slot_b(pid) == HOOK_B_STUB;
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
    /* 超时不再自动放行：是否兜底由 main 按槽状态分流（原生跳板可兜底、第三方占用继续 defer）。 */
    loader_log("guard: timeout %ds, not ready.\n", timeout_sec);
    return 0;
}

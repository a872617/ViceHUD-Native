#include "config.h"
#include "guard.h"
#include "log.h"

#include <unistd.h>
#include <ps5/kernel.h>

uint64_t
read_slot_b(pid_t pid) {
    return kernel_proc_getlong(pid, (intptr_t)HOOK_B_SLOT);
}

int
leonida_ready(pid_t pid) {
    uint64_t val = read_slot_b(pid);

    /* 原生跳板：尚无任何第三方桩。 */
    if (val == NATIVE_TRAMP_B) {
        loader_log("guard: slotB=0x%lx native, waiting.\n", val);
        return 0;
    }
    /* 已是自己的桩（重复注入，幂等）。 */
    if (val == HOOK_B_STUB) {
        loader_log("guard: slotB=0x%lx our stub already present.\n", val);
        return 1;
    }
    /* Leonida 桩段。 */
    if (val >= LEONIDA_STUB_LO && val <= LEONIDA_STUB_HI) {
        loader_log("guard: slotB=0x%lx leonida ready.\n", val);
        return 1;
    }

    /* 其它低地址第三方占用：保守不抢桩，继续等待。 */
    loader_log("guard: slotB=0x%lx unknown third-party, defer.\n", val);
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
    /* 超时降级放行：跨进程读槽受限/未就绪时不阻塞投递，顺序避让兜底。 */
    loader_log("guard: timeout %ds, defer guard and proceed.\n", timeout_sec);
    return 1;
}

#include "config.h"
#include "hook.h"

#include <sys/mman.h>
#include <ps5/kernel.h>

static uint64_t g_old_b = 0;
static uint64_t g_old_a = 0;

/* 提槽页为可写，执行回调式写入后还原保护。 */
static int
write_slot(pid_t pid, intptr_t slot, uint64_t value) {
    int prot = kernel_get_vmem_protection(pid, slot, 8);
    if (prot < 0) {
        return -1;
    }
    if (kernel_set_vmem_protection(pid, slot, 8,
                                    prot | PROT_READ | PROT_WRITE)) {
        return -1;
    }
    kernel_proc_setlong(pid, slot, (long)value);
    kernel_set_vmem_protection(pid, slot, 8, prot);
    return 0;
}

uint64_t
hook_chain_save(pid_t pid) {
    g_old_b = kernel_proc_getlong(pid, (intptr_t)HOOK_B_SLOT);
    g_old_a = kernel_proc_getlong(pid, (intptr_t)HOOK_A_SLOT);
    /* 链回上一插件桩：写入游戏内 old 跳板槽（旧 cf4c 布局）。 */
    kernel_proc_setlong(pid, (intptr_t)PTR_OLD_TRAMP, (long)g_old_b);
    return g_old_b;
}

int
hook_install(pid_t pid) {
    hook_chain_save(pid);

    /*
     * TODO（内层桩落地，待决策）：
     *   1. 在游戏进程内映射/拷贝字幕桩机器码到 HOOK_A_STUB / HOOK_B_STUB 段。
     *      - 路线 i：复用旧 cf4c 的 kSubStubBytes(0x103460) / kCardStubBytes(0x1036f0)
     *        机器码整体搬运（无需重建桩逻辑）。
     *      - 路线 ii：按逆向笔记从零重写桩（歌词解析 / 银行表匹配 / GFx 绘制）。
     *   2. 桩序言先 call old（PTR_OLD_TRAMP）链回 Leonida 桩，再跑自身逻辑。
     *   3. 确认目标段具备 RWX；不足则用 kernel_mprotect 提权。
     */

    if (write_slot(pid, (intptr_t)HOOK_B_SLOT, HOOK_B_STUB)) {
        return -1;
    }
    if (write_slot(pid, (intptr_t)HOOK_A_SLOT, HOOK_A_STUB)) {
        return -1;
    }
    return 0;
}

void
hook_uninstall(pid_t pid, uint64_t old) {
    if (old) {
        g_old_b = old;
    }
    write_slot(pid, (intptr_t)HOOK_B_SLOT, g_old_b);
    write_slot(pid, (intptr_t)HOOK_A_SLOT, g_old_a);
}

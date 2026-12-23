# ViceHUD Native PS5 — 逆向重建笔记

> 用途：无原始工程情况下，记录二创 ELF 的构建链、结构、挂点/桩、数据布局与待补功能落点，供找回工程或按 SDK 重建时对照。
> 分析对象：`GTA6 字幕增强.elf`（1,610,392 字节，md5 `3034f5d29febf157c0482d344983138f` 原件）。

## 1. 材料清单

| 文件 | 说明 |
|---|---|
| `GTA6 字幕增强.elf` | 单层 PS5 payload（FreeBSD PIE x86-64，未 strip，有 mangled 符号，无 DWARF） |
| `vicehud_banks.vhb` | 9,287,240 字节，指纹/字幕银行数据，未改动 |
| `ref_常驻版_署名.elf` | 范本：外层常驻壳 + 内嵌 Leonida 镜像；含通知/常驻参考 |
| PC 仓库 `Veyra-LocalizationPlus` | 仅 PC 端字幕逻辑/QML 布局参考，**不是**本 payload 源码 |

## 2. 构建链判定（ELF `.comment` / 符号）

- 编译器：`clang version 23.1.8`；链接：`LLD 23.1.8`；宿主：`Ubuntu clang 22.1.2 (1ubuntu1)`。
- 目标：FreeBSD ELF（EI_OSABI=0x09），PIE，靠自研 rtld/nid/syscall 框架加载，不依赖标准 PS5 libc 动态链。
- 运行时框架（编译进 payload 的源文件）：
  - `crt.c` `rtld_payload.c` `rtld_so.c` `rtld_sprx.c` `rtld_dlfcn.c` `nid.c` `syscall.c`
  - `kernel.c` `kernel_iommu.c` `kernel_procio.c` `klog.c` `mdbg.c` `patch.c` `scheduler.cpp` `memory.cpp` `fallback_malloc.cpp`
  - 标准件：libc++（异常/字符串/系统错误/新删除）、zlib（inflate/adler32/crc32）、libunwind
- 业务源文件：`main.cpp`、`patch.c`（业务类在匿名命名空间 `_ZN12_GLOBAL__N_1...`）。
- 判定：业务量小，主体是一套 PS5 payload runtime SDK（crt/rtld/nid/kernel 封装）。**重建前必须先有这套 SDK**。

## 3. 业务类与关键符号（vaddr，fileoff = vaddr + 0x4000）

### 顶层入口 / 会话
| 符号 | vaddr | 大小 | 说明 |
|---|---|---|---|
| `main` | 0x8d720 | — | 启动、pid 去重、回环轮询 |
| `run_session(pid, BankTable, TrackCache, ViceConfig)` | 0x8f5d0 | 0x57b4 | 单局会话主循环 |
| `on_signal` | 0x8e7a0 | — | 信号处理 |
| `logf` | 0x8e7b0 | — | 文件日志 `/data/vicehud/vicehud.log` |

### 内核/内存封装
| 符号 | vaddr | 说明 |
|---|---|---|
| `GameMem::getIm` / `putIm` | 0x95310 / 0xa37c0 | 8 字节读/写目标进程 |
| `GameMem::getIj` / `putIj` | 0x96050 / 0xa3740 | 4 字节读/写 |
| `GameMem::getId` | 0xa68a0 | 按 ID 读 |
| `GameMem::read(addr,buf,len)` | 0x95b70 | 批量读 |
| `GameMem::write(addr,buf,len)` | 0xa3050 | 批量写 |
| `kernel_proc_copyin` / `copyout` | 0x8460 / 0x8510 | 进程内存拷入/拷出 |
| `kernel_set_vmem_protection` | 0x4820 | 改页保护（RWX） |
| `__crt_syscall` | 0x3b0 | 经函数指针表发系统调用（rdi=号, rsi/rdx/rcx/r8/r9/[rsp+8]） |
| `klog_printf` / `klog_puts` | 0x470 / 0x650 | 内核 klog（syscall 0x259, arg1=7） |

### 桥接 / 业务类
| 类 | 关键方法（vaddr） |
|---|---|
| `PoliceCardBridge` | install 0x953a0(0x7cd)、uninstall 0x95c10、sync 0x96370(0x2927)、find_hud 0xa30e0、push_entry 0xa1660、show_banner 0xa70c0、on_song_start 0x9cbf0、update_scrolling_lyrics 0x9d030、on_song_stop 0x9d9d0、apply_tactical_event 0xa05e0、fade_out_lyrics 0x96170、reset_pool_slots 0xa2d70、find_or_alloc_pool_slot 0xa8ab0、estimate_lyric_height 0xa8c50、析构 0xa28e0 |
| `SubtitleBridge` | submit 0x95da0、withdraw 0x960e0、wait_done(MailboxHead,idx) 0xa3840 |
| `RadioMonitor` | begin_tick 0x98ca0、detect_active_song 0x9b450 |
| `MixerSnapshot` | build 0x9acf0、get_bus 0xa5fa0、read_input_sends 0xa6260 |
| `StationNameCache` | resolve 0x9bf10、析构 0xa27f0 |
| `TrackCache` | find 0x99be0、Entry 析构 0xa5980 |
| 数据类型 | `LyricCueInput`(0x9cf40/0x9cfe0)、`PoliceTacticalUpdate`、`PoliceCardEntry`、`PoliceRoleStyle`、`StationProbeDiag`、`ViceConfig`、`BankTable`、`MailboxHead`、`Candidate`、`CachedBank` |

## 4. 挂点与桩（游戏进程内地址）

### 挂点 A — 邮箱/队列回调（与 Leonida 不冲突）
- 挂点槽：`0x6f5d311`；桩落地：`0x8a0fea0`（kSubStub，0x284=644B）
- 桩表：kSubStubBytes 0x103460；kOrigHookCall 0x103450（5B 备份/还原）
- 桩行为：保存参数 → 跑桩内处理（偏移 0x40，邮箱/队列逻辑）→ 恢复寄存器 → `movabs rax,0x401050; jmp rax`（回原函数，**old 写死**）
- 相关段保护：`0x6f5c000`(0x4000)、`0x8a0c000`；邮箱头 `0x8a102a0/2a8/2ac/2bc`

### 挂点 B — GFx OnAcquire（与 Leonida 冲突点）
- 挂点槽：`0xa6caff0`；桩落地：`0x50c6f00`（kCardStub，0x12df=4831B）
- 桩表：kCardStubBytes 0x1036f0；kCardCaveAddr 0x1049d0（qword=0x50c6f00）
- 桩行为：序言 `mov rax,[0xe4d8010]; call rax`（先跑 old 跳板）→ 卡片/歌词逻辑 → 出口 `jmp rax`（`0x21516d0`/`0x214c170` 游戏中段）
- old 跳板：运行时读槽现值存入 `bridge+0x18` / `0xe4d8010`（**不写死基准**；本 elf 内不含原跳板 `0x1b53b30`）
- 校验/签名区：`0x50c7e00`、`0xe4d8000/008/010/018/020/028`、`0xe4d9000`、`0xe4dc000`、`0x628fd48/d50/d60/d68`；魔数 `0x56484d424f583036` / `0x56415741e5894855`
- 段保护：`0x50c4000`(0x8000)、`0xa6c8000`(0x4000)
- 其它运行时指针：`0xe133f80`、`0xe179e00`、`0xebbb860`、`0x707c1d0`、`0xd172590`

### 冲突机制（实锤）
- 字幕增强：自身签名校验通过后，**无条件**把 `0xa6caff0` 覆盖为 `0x50c6f00`，不检查槽是否已被占。
- Leonida：读槽必须等于原跳板 `0x1b53b30`（另槽 `0xa7df5a0` 期望 `0x90f0c10`），不等就 rollback + 弹冲突卡片。
- 谁后挂谁冲突；Leonida 后挂必弹（硬拒绝）。
- 本 elf 自带洞穴占用提示：`CAVE_A12 (0x%llx) occupied by another mod!`、`CAVE_B04 occupied by another mod!`。

## 5. 数据 / 配置 / 路径

| 路径 | 用途 |
|---|---|
| `/data/vicehud/vicehud.log` | 文件日志 |
| `/data/vicehud/vicehud.pid` | 单实例 pid |
| `/data/vicehud/stop` | 退出哨兵 |
| `/data/vicehud/config.ini` | 配置 |
| `/data/vicehud/vicehud.vhi` | 会话/状态 |
| `/data/vicehud/vicehud_banks.vhb` | 指纹/字幕银行数据 |

配置模板（`enabled / police_mode / police_bg_alpha / police_x / police_y / lyrics_enabled / lyrics_bilingual / lyrics_scroll / lyrics_banner / lyrics_anim_ms / lyrics_x / lyrics_y / reduced_motion`）。
TitleID 匹配：`PPSA38500`（常量 `0x3035383341535050`），进程名 `eboot.bin`。
版本串：`ViceHUD Native PS5 v0.7.1`；内部代号线索 `Ragnampaiza Version`。

## 6. 动态链接现状（补导入受限依据）

- 已链 NEEDED：`libkernel_web.sprx`、`libSceLibcInternal.sprx`、`libSceNet.sprx`。
- 已导入：`sceKernelGetAppInfo`；**未链 `libkernel_sys.sprx`**，无 `sceKernelSendNotificationRequest`。
- 表容量（实测）：`.dynamic` 21/21 槽满；`.dynsym` 451 项紧邻 `.hash`；`.dynstr` 尾空隙 7B；`.rela.dyn` 5032 项紧邻 `.note`；`.hash` nbucket=nchain=451；唯一 RWX 段 LOAD0 `.text` 到尾无可执行洞。
- 重定位：R_X86_64_RELATIVE(8) 4937 条，GLOB_DAT(6) 95 条。

## 7. 三项待补功能落点

### 7.1 桌面通知卡片
- 目标调用（范本逆出签名）：`sceKernelSendNotificationRequest(0, msg, 0xc30, 0)`，所属库 `libkernel_sys.sprx`。
- 范本链路：vsnprintf 拼串 → 写日志 → 通知系统调用。
- 单层 elf 阻塞：未链该库、动态表满无洞、无可执行代码洞、本机无 PS5/FreeBSD 交叉链、裸 syscall 号未知。
- 可行路径：源码工程里链 `libkernel_sys` + 调 notify；或由常驻壳侧发出（壳需已链该库）。

### 7.2 常驻
- 单层 payload 依附 eboot 地址空间，游戏退出即回收；系统层常驻必须独立外层壳进程（发现游戏 → socket 回连 ps5debug → 分块注入镜像 → 心跳 → 退出回环等下一局）。
- 范本壳参考：main 0x95a0、find_game 0x99d0(eboot.bin)、heartbeat 0x9b10；socket `127.0.0.1:15651`(0x3d23)；镜像区 `0xf050~0x99b560`；数据目录 `/data/leonida`。

### 7.3 与 Leonida 兼容
- 方案 A（不改代码，先试顺序）：先 Leonida 后字幕增强；字幕增强把 Leonida 桩当 old 存入 `0xe4d8010`，序言 `call rax` 链回。风险：两桩嵌套共用 GFx 上下文，UI 可能互踩，需真机验。
- 方案 B（源码重编）：挂点 B 写真链式（读槽现值存 old，桩尾 `call old`，不硬拒绝）；或与 Leonida 错开挂点。
- 方案 C（错挂点取舍）：放弃挂点 B，只保留挂点 A；B 上警情/卡片功能失效。

## 8. 找回工程的检索线索

关键词：`ViceHUD Native`、`v0.7.1`、`Ragnampaiza`、`vicehud`、`PoliceCardBridge`、`SubtitleBridge`、`RadioMonitor`、`MixerSnapshot`、`PPSA38500`、`GTA VI PS5 字幕`、`vicehud_banks.vhb`、`vicehud.vhi`。
工程特征：clang 23.1.8 / LLD 23.1.8、Ubuntu 宿主、PS5 payload SDK（crt/rtld/nid/kernel 封装）、C/C++ 混编、zlib+libc+++libunwind。

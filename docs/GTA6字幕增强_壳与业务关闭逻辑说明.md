# GTA6 字幕增强 —— 插件壳与内建业务关闭逻辑说明

> 供插件管理器集成"关闭本插件"逻辑使用。目标平台 FW6.02 / 游戏 PPSA38500（eboot.bin）。
> 核心结论：本插件由**两个独立进程**组成，只关其中一个不会完全停用。

## 1. 进程组成

| 角色 | 说明 | 生命周期 |
|---|---|---|
| **外层壳（loader / 投递器）** | 常驻后台，定位游戏进程 → 门控等待 Leonida 就位 → 把内嵌业务镜像投递进游戏 → 心跳盯本局 | 壳启动后一直常驻，跨局回环等待 |
| **内建业务（cf4c / ViceHUD Native）** | 被壳注入并 attach 到 eboot 进程，挂 A/B 槽桩，负责字幕、电台歌词、路人/警情卡片渲染推送 | 跟随本局游戏；退出时清理挂钩、干净退出 |

> 关键：**结束壳不会连带结束业务**。业务进程是独立的 daemon，挂在游戏上继续推送字幕；必须把两个进程都结束才算关闭。

## 2. 进程识别（以 pid 文件为准，不要按进程名批量杀）

| 项 | 外层壳 loader | 内建业务 daemon |
|---|---|---|
| pid 文件 | `/data/vicehud/loader.pid` | `/data/vicehud/vicehud.pid`（业务退出时自清） |
| 日志 | `/data/vicehud/loader.log` | `/data/vicehud/vicehud.log` |
| 配置 / 资源 | 无 | `/data/vicehud/config.ini`、`vicehud_banks.vhb`、`vicehud.vhi` |
| 进程名（comm） | `payload.elf`（改名未落地，不可靠） | `payload.elf`（不可靠） |
| 内存量级 | 壳自身约 5 MB | 业务约 15 MB+（含 banks） |
| PLM 槽位 | `local/GTA6字幕增强_常驻壳_包裹版` | 无独立槽位，由壳投递 |
| 槽位 ELF 路径 | `/data/pldmgr/payloads/local/GTA6字幕增强_常驻壳_包裹版/GTA6字幕增强_常驻壳_包裹版.elf` | — |

> 多个插件进程名都叫 `payload.elf`，**禁止按名字批量 kill**；一律读上表 pid 文件取号，并在进程列表里核对存活后再结束。

## 3. 控制接口（PLM HTTP 0.6.5）

- 地址：`http://192.168.31.50:8084`
- 请求头：`X-PLDMGR-Request: 1`
- 进程列表：`GET /processes_list`
- 结束进程：`POST /process_kill?pid=<pid>`（**仅 POST**，GET 返回 405；成功体 `{"ok":true,"message":"Killed"}`）
- 文件读写：FTP `2121`，匿名 `anonymous / anonymous@`，Passive 模式；中文路径逐段 URL 编码。

### 读取 pid（FTP 文本）
```
GET  ftp://192.168.31.50:2121/data/vicehud/loader.pid
GET  ftp://192.168.31.50:2121/data/vicehud/vicehud.pid
```

### 结束进程（HTTP）
```
POST http://192.168.31.50:8084/process_kill?pid=<pid>
Header: X-PLDMGR-Request: 1
```

## 4. 推荐关闭顺序

1. **结束内建业务**：读 `/data/vicehud/vicehud.pid` → `process_kill` 该 pid。
   - 业务先收 SIGTERM；1 秒后仍存活再补 SIGKILL。
   - SIGTERM 路径会走清理：隐藏 GFx 控件、还原 B 槽原生跳板、还原 A 槽桩，日志末尾 `ViceHUD Native PS5 v0.7.1 stopped cleanly`。
2. **结束外层壳**：读 `/data/vicehud/loader.pid` → `process_kill` 该 pid。
3. **清理残留 pid**：壳被强杀不会自清 `loader.pid`；若文件残留且旧 pid 已被内核复用给别的进程，下次注入的单实例去重会误判。结束后建议删除 `/data/vicehud/loader.pid`（业务退出一般已自清 `vicehud.pid`，删不掉属正常 550）。

> 顺序反过来（先壳后业务）也可以，但两个都必须结束；只杀壳 = 字幕仍在。

## 5. 挂钩点与卸载残留（FW6.02 / PPSA38500，eboot 内虚拟地址）

| 槽 | 地址 | 用途 | 自己桩 | 原生跳板 |
|---|---|---|---|---|
| A | `0x6f5d311` | GET_ENTITY_COORDS / 邮箱回调 | `0x8a0fea0` | — |
| B | `0xa6caff0` | GFx OnAcquire（与 Leonida 冲突点） | `0x50c6f00` | `0x1b53b30` |
| C | `0xa7df5a0` | ImageCreator 校验槽 | — | `0x90f0c10` |
| D | `0xa7ea780` | Leonida 第三挂点（旁证） | — | — |

- 业务正常 SIGTERM 退出会还原 A/B 槽；**SIGKILL 强杀可能把桩指针残留在游戏函数表**（指向已释放的业务内存）。
- 出现残留时，最彻底的方式是**重启本局游戏**，让 eboot 地址空间重建。

## 6. 软停用（不杀进程）

- 哨兵文件 `/data/vicehud/stop` 存在时，壳进入 idle，不再向新局投递业务；删掉哨兵恢复接管。
- 业务总开关：`/data/vicehud/config.ini` 的 `lyrics_enabled`（仅控制歌词通道，不影响路人/警情卡片）。

## 7. 误杀防护清单

- 杀前必须用 `/processes_list` 核对目标 pid 仍存活，且不是其他 daemon（如 133/134/135/195/342 等用户插件）。
- pid 每次重启都会漂移，禁止沿用旧快照 pid。
- 只认 pid 文件 + 启动记录归位；进程名 `payload.elf` 不能作为识别依据。
- 业务结束后若屏幕仍有旧字幕残影，重启游戏即可清除，不代表业务仍在运行。

## 8. 当前版本参考（2026-12-23）

- 壳产物 v24：MD5 `570ffe4fbdb86e7ea6c8c50f3f01bf56`，1,774,224 B；内嵌业务镜像 MD5 `99c6afb5560f51ac14d988355f2bb3d1`（未改动）。
- 壳门控：Leonida 挂桩后缓冲 2 秒复核槽位稳定，再投递业务；45 秒等待窗口，超时仍原生视为本局未开 Leonida 兜底放行。

# GTA6 字幕增强 loader（ps5-payload-sdk 壳包裹版）

FW6.02 / GTA6 PPSA38500。外层常驻壳 + 内嵌真机 cf4c 镜像，经本机 ps5debug 投递。

## 构建

```bash
export PS5_PAYLOAD_SDK=/home/user/Doubao/chats/38461418122489602/ps5-sdk/ps5-payload-sdk
make -C /home/user/Doubao/chats/38461418122489602/gta6_sub_plugin
# 产物：gta6_sub_plugin.elf（外层 ~156KB + 内嵌 cf4c 1.61MB ≈ 1.77MB）
```

## 内嵌基线（只读备份，勿换）

- `data/cf4c.bin` = `baseline/ps5_字幕增强_CF4C032D.elf`，MD5 `CF4C032D62B87DC32052F5ACC5C68137`，1,610,392 B。
- `data/cf4c_blob.o` 由 prospero-objcopy 从 cf4c.bin 生成；内嵌镜像在壳内 MD5 复核一致。

## 文件结构

| 文件 | 职责 |
|---|---|
| src/config.h | 逆向常量 / 通道参数 / 通知文案 |
| src/process.c | sysctl 枚举 eboot.bin(PPSA38500)，复查存活 |
| src/notify.c | `sceNotificationSend` 署名卡片：`GTA6 字幕增强已开启 By鱼加面` |
| src/guard.c | 门控：读槽 B 判定 Leonida 已挂桩，轮询等待 |
| src/deploy.c | 连 `127.0.0.1:15651` ps5debug，64KB 分块裸流推送内嵌 cf4c |
| src/main.c | 常驻回环：找游戏 → 门控 → 投递 → 通知 → 心跳 → 退出回环 |
| src/hook.c | （保留未编译）跨进程写桩占位，壳包裹路线不用 |

## 外层流程（参照 ref_shell.elf / LeonidaLoader 1.8）

1. 单实例/stop 哨兵检查。
2. `find_game` 定位 eboot.bin pid；找不到轮询 `POLL_INTERVAL_SEC`。
3. 门控：等 Leonida 先挂槽 B（`wait_leonida`，上限 `LEONIDA_WAIT_SEC`）。
4. `deploy_cf4c`：socket connect 127.0.0.1:15651 → 整段 write 内嵌 ELF → close。
5. 弹署名通知卡片（单局一次）。
6. 心跳监控游戏 pid 存活 / stop 哨兵；退出后回环等下一局。

## 待真机验证（本地未上机）

- ps5debug 15651 服务是否在跑、是否接受裸 ELF 流（ref 壳同协议）。
- 外层壳 kernel_web 跨进程读槽 B 门控权限是否足够。
- cf4c 被 ps5debug 加载后 hook 出字幕、与 Leonida/LPZ/VI 共存。
- cf4c 若中途自退出，外层是否需在心跳里检测槽位掉落并重推（当前仅监控进程存活）。

## 约束

- 不动真机现有插件；真机写操作前先备份。本工程仅本地编译，未上机。

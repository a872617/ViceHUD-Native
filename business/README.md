# ViceHUD Native

> **PS5 本机独立离线的 GTA VI 补充中文字幕与原生 HUD 增强插件（C++20 / Scaleform GFx）**
>
> 无需连接电脑、无需联网、普通显示器即可直接使用。直接读取游戏音频引擎与播放时钟，在 GTA VI 原生 4K 舞台上实时渲染四库中文字幕（警务电台、NPC 路人、电台 DJ / 脱口秀节目、798 首歌曲双语滚动歌词，共 1,262,119 条字幕）。

---

## 核心特性（v0.7.1）

- **100% PS5 本机离线运行**：单文件 ELF Payload（~1.6 MB）+ 轻量化压缩索引（~70 MB），断网、关电脑即可游玩；低开销事件驱动，几乎不影响帧率。
- **左侧警务面板（双模式）**：
  - 覆盖警用无线电、中央调度、空中单位、军方、扩音、塔台与场所广播。
  - **战术模式（默认）**：新警情左侧平滑滑入、旧消息下推、结束渐隐；内置警务事件状态机与态势条，按普通调度（冷白）、空中单位（青蓝）、紧急支援（琥珀）、路障部署 / 警员倒地 / 军方（红）自动分级标识，目标丢失时提供呼吸提示。
  - **基础模式**：可在配置文件中一键切回简洁纯黑半透明烟熏贴条。
- **右侧连续滚动双语歌词 + 歌曲/电台横幅**：
  - 无底框双层投影设计，5 槽位虚拟循环复用池 + `Sprite` `scrollRect` 视口裁切。
  - 支持上一句 / 当前高亮（中英双语） / 下一句预告，`EaseOutCubic` 逐帧时间驱动滚动（兼容 30 / 40 / 60 FPS），歌曲结束自动平滑淡出，仅主角开启车载电台或佩戴游戏内耳机时触发。
  - 切歌自动渐入显示**歌名、歌手与游戏原生本地化电台名称**。
- **底部原生字幕栏增强**：
  - 现场警察喊话、NPC 路人对话、敌方对讲、电台 DJ 与立体声脱口秀对话节目直接调用游戏原生字幕接口渲染，遇主线剧情字幕自动避让。
- **稳定与共存特性**：
  - 单实例 PID 锁（支持直接热升级/重加载）、读档后 HUD 重建自愈、链式 Hook 透传（可与 LeonidaLoader 等常见插件共存）、游戏大版本签名校验安全退出。

---

## 运行环境要求

- **主机**：已越狱 PS5，具备 ELF Payload 加载环境（如 `kstuff-ng` + `elfldr` / `pldmgr`）
- **游戏**：GTA VI `PPSA38500`（主程序 `01.002.001` 特征）
- **数据文件**：需搭配由 [Veyra-LocalizationPlus](https://github.com/liusihang/Veyra-LocalizationPlus) 数据集构建的 `vicehud.vhi` 与 `vicehud_banks.vhb`（本仓库仅包含源码与构建脚本，不含原始字幕数据库与游戏二进制文件）

---

## PS5 安装与使用

1. **上传字幕索引到 PS5 内置盘**（仅首次需要）：
   将构建好（或从 Release 下载）的两个索引文件放到 PS5 精确路径：
   ```text
   /data/vicehud/vicehud.vhi
   /data/vicehud/vicehud_banks.vhb
   ```
2. **加载插件**：
   将 `ViceHUD-Native.elf` 放入 U 盘根目录或常用 Payload 目录，进入 GTA VI 游戏画面后加载。底部出现 `ViceHUD Native v0.7.1 已启动` 即表示运行正常。
3. **个性化配置（可选）**：
   首次运行会在 `/data/vicehud/config.ini` 自动生成默认配置，可按需修改：
   ```ini
   enabled=1
   police_mode=tactical      # tactical（战术模式）| basic（基础模式）
   police_bg_alpha=0.42
   police_x=86
   police_y=606
   lyrics_enabled=1
   lyrics_bilingual=1        # 1=中英双语, 0=仅中文
   lyrics_scroll=1           # 1=连续滚动, 0=淡入淡出
   lyrics_banner=1           # 切歌歌名/歌手/电台横幅
   lyrics_anim_ms=280
   lyrics_x=2480
   lyrics_y=824
   reduced_motion=0          # 1=减少动态效果（适合显示器开启 MEMC 运动补偿时减少拖影）
   ```
4. **游戏中途手动关闭**：
   在 PS5 上新建空文件 `/data/vicehud/stop`，插件会在 1 秒内隐藏所有控件、恢复钩子并安全退出。运行日志位于 `/data/vicehud/vicehud.log`（自动限制在 512 KB 内）。

---

## 架构概览

```text
ViceHUD-Native/
├── core/                 # 跨平台 C++20 核心（VHUD01LE 压缩索引读取器、字幕调度器、展示状态机）
├── ps5/
│   ├── main.cpp          # PS5 独立常驻进程（音频节点/混音图监听、电台时钟、歌词引擎、警务状态机）
│   ├── card_stub.c       # 驻留游戏内的通用 GFx 槽位渲染微内核（12 文本 + 8 矩形 + scrollRect + EaseOutCubic）
│   ├── sub_stub.c        # 驻留游戏内的原生底部字幕桥接 Stub
│   ├── gfx_protocol.h    # 进程间纯 RW 共享邮箱协议（零 RWX 映射）
│   ├── vice_config.h     # config.ini 持久化与警务事件状态机
│   ├── track_metadata.h  # 798 首歌曲歌名与歌手静态索引
│   ├── gen_card_stub.py  # 编译游戏内 GFx 微内核为 C 头文件
│   └── build_ps5.ps1     # PS5 ELF 一键构建脚本
├── adapters/             # 桌面回放模拟器与适配接口
├── tools/                # 索引构建脚本（build_index.py, build_banks.py, gen_track_metadata.py）
├── tests/                # 19 组 CTest 桌面回归测试
└── third_party/          # zlib 1.3.1 解压源码、nlohmann/json（测试用）
```

---

## 从源码构建

### 1. 桌面核心与 19 组回归测试（Windows / MSVC / CMake）

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DVICEHUD_LOCAL_CATALOG=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### 2. 构建 PS5 独立 ELF（需 `ps5-payload-sdk` + `llvm-mingw`）

设置环境变量指向本地工具链后运行构建脚本：

```powershell
$env:LLVM_MINGW_BIN  = "path\to\llvm-mingw\bin"
$env:PS5_PAYLOAD_SDK = "path\to\ps5-payload-sdk"

# 可选：若修改了 ps5/card_stub.c，先重新生成微内核头文件
python ps5/gen_card_stub.py

# 编译并链接 build-ps5/ViceHUD-Native.elf
powershell -ExecutionPolicy Bypass -File ps5/build_ps5.ps1
```

### 3. 从 Veyra 四库 SQLite 构建压缩索引（可选）

```powershell
python tools/build_index.py
python tools/build_banks.py
python tools/gen_track_metadata.py path\to\music\tracks.sqlite
```

---

## 致谢与开源许可

- 四库中文字幕与时间轴数据源自开源项目 [Veyra-LocalizationPlus](https://github.com/liusihang/Veyra-LocalizationPlus)。
- PS5 Payload 工具链基于 [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk)。
- 音频流/文本存储/Scaleform 机制研究参考了开源社区项目（Leonida Cue、Radio 305 等）。
- 内置压缩源码遵循 [zlib License](third_party/zlib/LICENSE)，JSON 库遵循 MIT License。
- 本项目源码基于 [MIT License](LICENSE) 开源，仅供学习交流使用。

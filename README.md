# ViceHUD Native

> PS5 本机离线运行的 **GTA VI 补充中文字幕与 HUD 增强插件**：在游戏原生 4K 舞台上实时渲染警务调度 / 对讲、NPC 路人对白、电台 DJ 与歌曲双语滚动歌词，并在外层包裹常驻壳，实现跨局自动接管、与其他插件链式共存和网页可视化配置。

- **原作者源代码**：vyouweiyou
- **优化修改**：鱼加面
- **当前版本**：1.1.41
- **平台**：FW 6.02 / GTA VI（PPSA38500）

---

## 一、功能特性

### 字幕与 HUD 增强（业务本体）
- **警务调度 / 对讲面板**：覆盖警用无线电、中央调度、空中单位、军方、扩音、塔台与场所广播；战术模式新警情左侧滑入、旧消息下推、结束渐隐，并按紧急程度分级配色。
- **NPC 路人与现场喊话**：现场警察喊话、路人对话、敌方对讲直接走游戏原生字幕接口渲染。
- **电台歌词**：右侧连续滚动双语歌词，支持上一句 / 当前高亮（中英双语）/ 下一句预告；切歌自动渐入显示歌名、歌手与电台名称。
- **多通道共存**：剧情台词、对讲调度、电台歌词同时显示，互不顶替。
- **电台歌词稳定显示**：换车、关台后不再残留、不再反复闪烁。
- **对讲调度降噪**：未真正出声的背景混响调度语音不再误弹卡片。

### 常驻壳（外层二创）
- **跨局常驻接管**：退游再开自动重新投递业务，无需每局手动注入。
- **插件链式共存**：等待其他插件先挂桩后再接入，按链式 hook 顺序共存，不硬抢原生槽位。
- **通知分级**：带署名的启动通知全生命周期只弹一次，后续投递与兜底重投不重复弹窗。
- **投递安全**：读槽状态三分类 + 连续确认 + 投递前存活复核，降低开关游戏时的异常概率。
- **内置设置网页**：壳内置 HTTP 服务（端口 **10271**），深色前端可调节开关、字幕 / 歌词位置、透明度、灵敏度，提供预览框与「还原默认值」；歌词字号、对讲卡大小·字号（字号与卡片宽度、行距同比联动，防文字出框）均可拖动缩放，歌曲信息卡（歌名 / 歌手·电台）字号随歌词滑块同比缩放，电台灵敏度为连续进度条，改动即时热重载，无需重启业务；网页可一键结束业务实例与常驻壳，自动回收进程并清理 pid 文件。

### 设置网页
![设置网页](screenshots/07_settings_webui.jpeg)

---

## 二、游戏内效果

| 夜间电台歌词 | 白天路人字幕 + 电台 |
|---|---|
| ![夜间歌词](screenshots/01_radio_lyrics_night.jpg) | ![路人字幕](screenshots/02_npc_subtitle_radio.jpg) |

| 白天交火调度卡 | 白天电台歌词 |
|---|---|
| ![交火调度](screenshots/03_dispatch_combat.jpg) | ![白天歌词](screenshots/04_radio_lyrics_day.jpg) |

| 夜间双语歌词 | 夜间枪战对讲 + 警员字幕 |
|---|---|
| ![夜间双语](screenshots/05_bilingual_lyrics_night.jpg) | ![枪战对讲](screenshots/06_dispatch_police_subtitle.jpg) |

---

## 三、目录结构

```
ViceHUD-Native/
├── business/               # 业务字幕增强本体（原作者 v0.7.1 源码，含二创小补丁）
│   ├── ps5/                # PS5 适配层、main.cpp、配置头、渲染 stub
│   ├── core/               # 索引 / 调度 / 展示核心
│   ├── adapters/           # 平台适配
│   ├── tests/ tools/       # 用例与构建工具
│   └── third_party/        # json、zlib 等第三方依赖
├── loader/                 # 外层常驻壳工程（二创）
│   ├── src/                # 壳源码：常驻回环、门控、投递、通知、网页服务
│   └── data/web_page.html  # 内嵌设置页源码
├── web-preview/            # 设置页独立预览（与壳内嵌页保持一致）
├── docs/                   # 变更说明、关闭逻辑、基线核对与排查笔记
├── legacy/                 # 历史源码快照（基线与各版本 .bak 留存）
├── screenshots/            # 游戏内实拍与设置页截图
└── releases/               # 历史版本产物清单（二进制见 Release 附件）
```

---

## 四、运行环境

- **主机**：已越狱 PS5，具备 ELF Payload 加载环境（如 `kstuff-ng` + `elfldr` / `pldmgr`）。
- **游戏**：GTA VI `PPSA38500`（主程序 `01.002.001` 特征）。
- **数据文件**：需搭配由 Veyra-LocalizationPlus 数据集构建的字幕索引 `vicehud.vhi` 与词库 `vicehud_banks.vhb`。**本仓库仅包含源码与构建脚本，不含原始字幕数据库与游戏二进制文件。**

---

## 五、安装与使用

1. **上传字幕索引到 PS5 内置盘**（仅首次）：
   ```text
   /data/vicehud/vicehud.vhi
   /data/vicehud/vicehud_banks.vhb
   ```
2. **加载插件**：将打包好的壳 ELF 放入常用 Payload 目录，进入 GTA VI 画面后加载；出现「GTA6 字幕增强已开启」即运行正常。
3. **网页配置（可选）**：浏览器访问 `真机IP:10271`（如 `192.168.x.x:10271`），调整开关、位置、透明度与灵敏度，保存后即时生效；「还原默认值」可一键复位。
4. **配置文件**：首次运行在 `/data/vicehud/config.ini` 生成默认配置，也可直接编辑；重启业务后生效。

### 常用配置项

```ini
enabled=1
police_mode=tactical      # tactical（战术模式）| basic（基础模式）
police_bg_alpha=0.42
police_x=86
police_y=606
lyrics_enabled=1
lyrics_bilingual=1         # 1=中英双语, 0=仅中文
lyrics_scroll=1
lyrics_banner=1
lyrics_anim_ms=280
lyrics_x=2480
lyrics_y=824
reduced_motion=0
```

---

## 六、构建

### 业务本体
```bash
bash business/build_linux.sh
```

### 常驻壳
```bash
export PS5_PAYLOAD_SDK=<ps5-payload-sdk 路径>
make -C loader
```
产物为外层壳 ELF，内嵌业务镜像；打包前后均对内嵌段做 MD5 复核。

---

## 七、版本与历史版本

- 主干源码对应当前 **v1.1.41**。
- 历史打包产物（v2 ~ v41 壳 ELF，含大小与 MD5 清单）见仓库 Release；`releases/` 目录留存版本清单。
- `legacy/` 留存各阶段源码快照，便于回溯与对比。

### 署名与许可
- 业务本体沿用原作者 **vyouweiyou** 的源代码；**优化修改：鱼加面**。
- 源码许可见 `business/LICENSE`（MIT）。

> 免责声明：本项目仅用于学习与个人研究，不包含、不分发任何受版权保护的游戏资源；请在遵守当地法律与游戏条款的前提下使用。

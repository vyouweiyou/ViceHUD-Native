# ViceHUD Native

> **PS5 本机独立离线的 GTA VI 补充中文字幕与原生 4K HUD 增强插件（C++20 / Scaleform GFx）**
>
> 无需连接电脑、无需联网、普通显示器即可直接使用。直接读取游戏音频引擎与播放时钟，在 GTA VI 原生 4K 舞台上实时渲染四库中文字幕（警务电台、NPC 路人、电台 DJ / 脱口秀节目、798 首歌曲双语滚动歌词，共 1,262,119 条字幕）。

---

## 核心特性（v0.10.1）

- **单文件双版本兼容 + 多区包体自动识别（实验性）**：自动识别 GTA VI **`01.002.001`** 与 **`01.003.001`** 主程序特征（`PPSA38500` 实机已验证）；不再写死单一 Title ID，基于只读主程序代码特征实验性支持 **`PPSA01547` 及其他同构区服 `PPSA*` 包体**，未匹配未知大版本时自动安全退出，绝不误写游戏内存。
- **100% PS5 本机离线运行**：单文件 ELF Payload（~1.62 MB）+ 轻量化压缩索引（~70 MB），断网、关电脑即可游玩；按需事件驱动，几乎不影响帧率。
- **游戏内纯离线原生 4K 手柄设置面板（支持 DualSense 触摸板滑动）**：
  - 无需联网、无需退出游戏、无需安装额外 PKG；游戏中单指**触摸板向左滑**（默认，支持改为向右/向上/向下滑或 `L1+R1+下`）即可直接呼出居中 4K 原生设置面板；
  - 内置 4 大分页（通用 / 滚动歌词 / 警务面板 / NPC 与灵敏度），打开期间自动屏蔽导航按键穿透到游戏（配备 0.5 秒防锁死看门狗心跳），并带右侧滚动条 + 底部淡出预告行，调参时**左右两侧警务卡与滚动歌词实时预览**，按圆圈保存写入 `/data/vicehud/config.ini` 并与网页端自动同步。
- **内置轻量局域网 Web 设置面板（端口 `10271`）+ 配置热重载**：
  - 同局域网用手机或电脑浏览器打开 `http://<PS5-IP>:10271/` 即可实时调节全部开关、字号与卡片同比缩放（`0.80–2.50x`）、坐标、透明度、音频灵敏度、减少动态效果（MEMC 友好）、一键还原默认及一键安全退出；
  - 修改即时热重载生效，无需重启游戏；断网时自动退回纯离线模式读取本地 `/data/vicehud/config.ini`。
- **左侧警务面板（双模式 + 事件状态机）**：
  - 覆盖警用无线电、中央调度、空中单位、军方、扩音、塔台与场所广播。
  - **战术模式（默认）**：新警情左侧平滑滑入、旧消息下推、结束渐隐；内置警务事件状态机与态势条，按普通调度（冷白）、空中单位（青蓝）、紧急支援（琥珀）、路障部署 / 警员倒地 / 军方（红）自动分级标识，目标丢失时提供呼吸提示。
  - **基础模式**：可随时在网页或配置中一键切回简洁纯黑半透明烟熏贴条。
- **右侧连续滚动双语歌词 + 歌曲/电台横幅**：
  - 无底框双层投影设计，5 槽位虚拟循环复用池 + `Sprite` `scrollRect` 视口裁切；支持三排（上一句/当前/下一句）或双排（当前/下一句）切换。
  - `EaseOutCubic` 逐帧时间驱动滚动（兼容 30 / 40 / 60 FPS），支持车载主驾、游戏内耳机与**副驾驶（伴侣开车）**稳定听歌与电台对话（基于 `RadioMgr+0x980` 活跃流表 + 混音车道增益及 1.5s 迟滞防闪烁），并配备 WavePool 实时发声门控 + 播放时钟 Freeze Guard 防止关台残留。
  - 切歌自动渐入显示**歌名、歌手与游戏原生本地化电台名称**（自动剥离 RAGE GXT2 内联标签）。
- **底部原生字幕栏增强 & NPC 仲裁**：
  - 现场警察喊话、NPC 路人对话、敌方对讲、电台 DJ 串词 / 广告 / 立体声脱口秀节目均调用游戏原生字幕接口渲染，遇主线剧情字幕自动避让。
  - 内置 NPC 嘈杂场景仲裁（近距门限、支持在“路人最大行数”中设为 `关闭 / 1 行 / 2 行`，默认 1 行、1400ms 驻留与当前说话人锁焦）。
- **稳定与生态共存**：
  - 单实例 PID 锁（支持直接热升级/重加载）、读档后 HUD 重建自愈、LeonidaLoader 共存时序门控（链式透传，消除 `GFx OnAcquire` 冲突）。

---

## 运行环境要求

- **主机**：已越狱 PS5，具备 ELF Payload 加载环境（如 `kstuff-ng` + `elfldr` / `pldmgr`）
- **游戏**：GTA VI `PPSA38500`（实机已验证，自动兼容 **`01.002.001`** 与 **`01.003.001`**）；实验性兼容 `PPSA01547` 及其他同构 `PPSA*` 区服包体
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
   将 `ViceHUD-Native.elf` 放入 U 盘根目录或常用 Payload 目录，进入 GTA VI 游戏画面后加载。底部出现 `ViceHUD Native v0.10.1 已启动` 即表示运行正常。
3. **游戏内离线手柄调参（推荐，纯断网可用）**：
   游玩时单指**向左滑 DualSense 触摸板**即可呼出原生设置面板：`L1/R1` 切页、`↑↓` 选行、`←→` 调参（左右实时预览）、`三角` 还原默认、`圆圈`（或再次左滑）保存关闭。可在「通用 → 菜单呼出方式」切换四向滑动、`L1+R1+下` 或关闭快捷键。
4. **局域网网页设置（可选）**：
   保持手机/电脑与 PS5 在同一局域网，浏览器访问 `http://<PS5-IP>:10271/` 即可实时调参并保存至 `/data/vicehud/config.ini`；断网游玩时直接读取本地配置，不受影响。
5. **游戏中途手动关闭**：
   在设置网页点击「安全退出插件」，或在 PS5 上新建空文件 `/data/vicehud/stop`，插件会在 1 秒内隐藏所有控件、恢复钩子并安全退出。运行日志位于 `/data/vicehud/vicehud.log`（自动限制在 512 KB 内）。

---

## 架构概览

```text
ViceHUD-Native/
├── core/                 # 跨平台 C++20 核心（VHUD01LE 压缩索引读取器、字幕调度器、展示状态机）
├── ps5/
│   ├── main.cpp          # PS5 独立常驻进程（音频节点/混音图监听、电台时钟、歌词引擎、警务状态机、热重载）
│   ├── game_profile.h    # 双版本运行时地址表（01.002.001 + 01.003.001 自动识别）
│   ├── card_stub.c       # 驻留游戏内的通用 GFx 槽位渲染微内核（12 文本 + 8 矩形 + scrollRect + EaseOutCubic）
│   ├── sub_stub.c        # 驻留游戏内的原生底部字幕桥接 Stub
│   ├── pad_stub.c        # 驻留游戏内的 DualSense 按键/触摸板桥接 Stub（184 B，含 0.5s 防锁死看门狗）
│   ├── gfx_protocol.h    # 进程间纯 RW 共享邮箱协议（零 RWX 映射）
│   ├── native_menu.h     # 游戏内 4K 原生手柄设置菜单状态机与四向触摸板滑动手势识别
│   ├── vice_config.h     # config.ini 持久化、JSON 序列化与警务事件状态机
│   ├── web_settings.h    # 内置单线程局域网 HTTP 设置网页（端口 10271）
│   ├── track_metadata.h  # 798 首歌曲歌名与歌手静态索引
│   ├── gen_card_stub.py  # 编译双版本游戏内 Stub 为 C 头文件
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

```powershell
$env:LLVM_MINGW_BIN  = "path\to\llvm-mingw\bin"
$env:PS5_PAYLOAD_SDK = "path\to\ps5-payload-sdk"

# 可选：若修改了 ps5/card_stub.c 或 ps5/sub_stub.c，先重新生成双版本微内核头文件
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
- 音频流/文本存储/Scaleform 机制研究参考了开源社区项目（Leonida Cue、Radio 305 等）；局域网 Web 设置面板与字号联动缩放思路受益于社区二次开发交流。
- 内置压缩源码遵循 [zlib License](third_party/zlib/LICENSE)，JSON 库遵循 MIT License。
- 本项目源码基于 [MIT License](LICENSE) 开源，仅供学习交流使用。

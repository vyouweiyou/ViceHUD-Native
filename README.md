# ViceHUD Native

<p align="center">
  <b>PS5 本机纯离线 GTA VI 补充中文字幕与原生 4K HUD 增强插件（C++20 / Scaleform GFx）</b>
</p>

<p align="center">
  <b>简体中文</b> | <a href="README.en.md">English</a> ·
  <a href="https://github.com/vyouweiyou/ViceHUD-Native/releases">下载 Release</a> ·
  <a href="CHANGELOG.md">更新日志</a> ·
  <a href="https://github.com/vyouweiyou/ViceHUD-TV">未越狱 PS5 显示器版 (ViceHUD-TV)</a>
</p>

![ViceHUD Native v0.10.1 游戏内实机界面](docs/images/vicehud-native-v0101-ingame.jpg)
*PS5 实机 4K 画面：居中原生离线手柄设置面板（支持触摸板左滑呼出）、左侧警务电台实时预览与右侧双语滚动歌词实时预览。*

---

## 简介

**ViceHUD Native** 直接读取 PS5 内存中 GTA VI 音频引擎的实时播放事件与播放时钟，在游戏原生 4K Scaleform/GFx 舞台上渲染四库中文字幕（警务电台、路人 NPC、电台 DJ / 脱口秀 / 广告、798 首歌曲双语滚动歌词，共 `1,262,119` 条字幕）：

- **100% PS5 本机纯离线**：无需电脑、无需采集卡、无需联网、普通显示器即可游玩，不影响 HDR / VRR 与原画质。
- **整包仅 ~68 MB**：事件驱动查压缩索引，不依赖数 GB 的声纹指纹库，延迟极低且不串台。
- **游戏内纯离线 4K 手柄菜单**：单指**向左滑 DualSense 触摸板**即呼即调（带左右实时预览、防按键穿透、0.5 秒防锁死看门狗），同时可选局域网网页设置面板（`:10271`）。

> 💡 **如果你使用的是未越狱 PS5**：请查看姐妹项目 [**ViceHUD-TV**](https://github.com/vyouweiyou/ViceHUD-TV)（面向安卓智能显示器 HDMI 音频采集的声纹识别方案）。

---

## 玩家快速安装与升级

### 1. 我该下载哪个文件？

前往 [Releases](https://github.com/vyouweiyou/ViceHUD-Native/releases) 页面，按你的情况二选一即可（**程序版本与字幕数据库版本解耦管理**）：

| 适用人群 | 推荐下载 | 大小 | 说明 |
| :--- | :--- | :--- | :--- |
| **首次安装新用户** | `ViceHUD-Native-v0.10.2-PS5.zip` | ~68 MB | 完整包：含 `ViceHUD-Native.elf` + 四库压缩索引 + 使用说明 |
| **v0.5.x – v0.10.1 老用户升级** | `ViceHUD-Native.elf` | ~1.7 MB | **增量直替**：数据库无变动，只换这一个 ELF 即可无损热升级 |
| **仅需字幕索引文件** | `ViceHUD-DB-2026.12.7.zip` | ~66 MB | 独立字幕库包（`VHUD01LE` / `VHB1`，源自 Veyra `2026.12.7`） |

### 2. 两步安装

1. **上传字幕库到 PS5 内置盘（仅首次需要）**：
   通过 FTP / PS5Upload / PS5-Xplorer 将压缩包内的两个索引文件放入精确路径：
   ```text
   /data/vicehud/vicehud.vhi
   /data/vicehud/vicehud_banks.vhb
   ```
2. **加载插件（每次进游戏）**：
   将 `ViceHUD-Native.elf` 放入 U 盘根目录或常用 Payload 目录，进入 GTA VI 画面后加载。屏幕底部出现 **`ViceHUD Native v0.10.2 已启动 · 触摸板向左滑打开设置`** 即表示运行正常。

### 3. 游戏内调参与安全关闭

- **纯离线手柄菜单（推荐）**：游玩时单指**向左滑 DualSense 触摸板**打开设置面板：
  - `L1 / R1` 切页 · `↑ / ↓` 选行 · `← / →` 调参（左右同步预览）· `三角` 还原默认 · `圆圈`（或再次左滑）保存退出。
  - 可在「通用 → 菜单呼出方式」改设四向滑动、`L1+R1+下` 或关闭；在「滚动歌词」可切换 **`歌词排数模式`（三排/双排）** 与 **`剧情对白时歌词`（保持显示/自动避让）**；在「NPC 与灵敏度 → 路人最大行数」可切换 **`关闭 / 1 行 / 2 行`**。
- **局域网网页设置（可选）**：同局域网浏览器访问 `http://<PS5局域网IP>:10271/` 实时热重载调参，与手柄菜单共享 `/data/vicehud/config.ini`。
- **中途安全卸载**：在网页点击「安全退出插件」，或在 PS5 新建空文件 `/data/vicehud/stop`，插件将在 1 秒内清理控件并安全退出。

---

## 兼容性矩阵

### 游戏版本与区服支持

| 游戏 / 区服 Title ID | 主程序版本 | 支持状态 | 说明 |
| :--- | :--- | :--- | :--- |
| GTA VI `PPSA38500` | `01.002.001` | ✅ 已实机验证 | 自动识别，完整支持全部四库与原生菜单 |
| GTA VI `PPSA38500` | `01.003.001` | ✅ 已实机验证 | 单文件自动适配，与 `002` 共用同一 ELF |
| GTA VI `PPSA01547` | `01.002.001` / `01.003.001` | 🧪 实验性支持 | 取消 Title ID 写死，基于只读代码特征自动匹配（欢迎实测反馈） |
| 其他同构 `PPSA*` 区服 | `01.002.001` / `01.003.001` | 🧪 实验性支持 | 若 `eboot.bin` 内存布局一致则即插即用；不一致时自动安全退出 |
| 未知新大版本（如未来 `01.004+`） | 未适配 | 🛡️ 自动保护退出 | 严格校验函数入口特征码，不匹配绝不写入游戏内存 |

### 字幕库与生态共存

- **字幕数据库版本**：当前使用 `VHUD01LE` / `VHB1` 索引格式（对应上游 Veyra-LocalizationPlus **`2026.12.7`** 数据集）。程序与数据库独立版本管理，后续如上游字幕库更新可单独替换 `.vhi` / `.vhb`。
- **LeonidaLoader 共存**：内置启动时序礼让门控与 `scePadReadState` / GFx 链式透传，在 `01.002.001` 下可和平共存。注：原版 LeonidaLoader 本身暂不支持 `01.003.001`，`003` 玩家若混用第三方修改器请留意冲突。
- **中文 AI 配音包**：如与其他中文配音插件冲突请二选一；本插件定位为轻量离线并保留原版英文配音体验。

---

## 核心特性一览

- **左侧警务面板（双模式 + 战术状态机）**：覆盖警用无线电、中央调度、空中单位、军方、扩音、塔台与场所广播；默认战术模式支持滑入/下推/渐隐、分级着色态势条与目标丢失呼吸提示，也可一键切回极简烟熏贴条。
- **右侧连续滚动双语歌词 + 切歌横幅**：5 槽位虚拟循环复用池 + `scrollRect` 视口裁切，`EaseOutCubic` 时间驱动滚动（兼容 30/40/60 FPS），支持三排/双排切换；完整支持**主驾、游戏内耳机与副驾驶（伴侣开车）**稳定听歌与电台对话，带发声门控与播放时钟防冻结保护。
- **底部原生字幕栏增强 & NPC 仲裁**：现场警察喊话、路人 NPC 对话（支持关闭 / 单行 / 双行、近距门限与说话人锁焦）、敌方对讲、电台 DJ / 广告 / 脱口秀；直接调用原生字幕接口，遇主线剧情自动避让。
- **安全与自愈**：纯 RW 进程间共享邮箱（零 RWX 映射）、单实例 PID 锁（支持直接热升级）、读档后 HUD 重建自愈。

---

## 常见问题排查（FAQ）

1. **怎么确认插件正常挂载，或者排查问题？**
   查看 PS5 内置盘日志 `/data/vicehud/vicehud.log`（自动限制在 512 KB 以内）。正常加载后会记录识别到的 `Title ID`、游戏版本号（`01.002.001` / `01.003.001`）以及每 30 秒一次的心跳状态。
2. **加载后无提示或提示版本不支持？**
   检查日志是否显示 `Unsupported GTA VI build`——说明当前游戏补丁版本尚未收录到 `game_profile.h`，插件已主动退出以保护游戏稳定性。
3. **之前用过社区版在 `config.ini` 里写了 `npc_enabled=0`，升级后还能生效吗？**
   可以。`v0.10.1` 自动兼容读取 `npc_enabled=0` 并映射为 `npc_max_lines=0`（关闭路人字幕）。
4. **开启手柄菜单会不会导致手柄锁死？**
   不会。游戏内 `pad_stub.c` 内置 30 帧（约 0.5 秒）看门狗心跳：若后台进程异常退出或停止心跳，输入拦截会自动在半秒内解除，游戏原生操作立即恢复。

---

## 开发者从源码构建

### 仓库结构

```text
ViceHUD-Native/
├── core/                 # 跨平台 C++20 核心（VHUD01LE 索引读取器、调度器、状态机）
├── ps5/
│   ├── main.cpp          # PS5 独立常驻进程（音频节点/混音图监听、电台时钟、歌词/警务引擎）
│   ├── game_profile.h    # 双版本运行时地址表（01.002.001 + 01.003.001）
│   ├── card_stub.c       # 驻留游戏内的通用 GFx 槽位渲染微内核
│   ├── sub_stub.c        # 驻留游戏内的原生底部字幕桥接 Stub
│   ├── pad_stub.c        # 驻留游戏内的 DualSense 按键/触摸板桥接 Stub（184 B）
│   ├── gfx_protocol.h    # 进程间纯 RW 共享邮箱协议
│   ├── native_menu.h     # 4K 原生手柄设置菜单与四向触摸板手势识别
│   ├── vice_config.h     # config.ini 持久化、JSON 序列化与警务事件状态机
│   ├── web_settings.h    # 内置单线程局域网 HTTP 设置网页（端口 10271）
│   ├── gen_card_stub.py  # 编译双版本游戏内 Stub 为 C 头文件
│   └── build_ps5.ps1     # PS5 ELF 一键构建脚本
├── adapters/             # 桌面回放模拟器
├── tools/                # 索引构建脚本（build_index.py, build_banks.py, gen_track_metadata.py）
├── tests/                # 桌面 CTest 回归测试（默认离线 17 项 / 含本地 Veyra 数据完整 20 项）
├── .github/workflows/    # GitHub Actions 自动化构建与回归测试
└── third_party/          # zlib 1.3.1 解压源码、nlohmann/json（测试用）
```

### 1. 桌面核心构建与回归测试（Windows / Linux）

- **默认离线回归测试（17 项，不依赖外部字幕库，与 GitHub Actions CI 一致）**：
  ```powershell
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVICEHUD_LOCAL_CATALOG=OFF
  cmake --build build --config Release
  ctest --test-dir build -C Release --output-on-failure
  ```
- **完整回归测试（20 项，额外校验本地 `local/vicehud.vhi` 与相邻 Veyra `2026.12.7` 目录）**：
  ```powershell
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVICEHUD_LOCAL_CATALOG=ON
  cmake --build build --config Release
  ctest --test-dir build -C Release --output-on-failure
  ```

### 2. 构建 PS5 独立 ELF（需 `ps5-payload-sdk` + `llvm-mingw`）

```powershell
$env:LLVM_MINGW_BIN  = "path\to\llvm-mingw\bin"
$env:PS5_PAYLOAD_SDK = "path\to\ps5-payload-sdk"

# 可选：若修改了 ps5/card_stub.c、sub_stub.c 或 pad_stub.c，先重新生成双版本头文件
python ps5/gen_card_stub.py

# 编译并链接 build-ps5/ViceHUD-Native.elf
powershell -ExecutionPolicy Bypass -File ps5/build_ps5.ps1
```

### 3. 从 Veyra 四库 SQLite 独立重建字幕索引（可选）

```powershell
python tools/build_index.py
python tools/build_banks.py
python tools/gen_track_metadata.py path\to\music\tracks.sqlite
```

---

## 致谢与开源许可

- 四库中文字幕与时间轴数据源自开源项目 [Veyra-LocalizationPlus](https://github.com/liusihang/Veyra-LocalizationPlus)（`2026.12.7` 数据集，感谢原作者及社区翻译贡献）。
- PS5 Payload 工具链基于 [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk)。
- 音频流/文本存储/Scaleform 机制研究参考了开源社区项目（Leonida Cue、Radio 305 等）；局域网 Web 面板、字号同比缩放、多区包体验证与路人关闭开关等思路受益于社区热心坛友的交流与实测反馈。
- 内置压缩源码遵循 [zlib License](third_party/zlib/LICENSE)，测试用 JSON 库遵循 MIT License。
- 本项目源码基于 [**MIT License**](LICENSE) 开源，仅供学习交流使用。

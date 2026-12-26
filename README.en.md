# ViceHUD Native

<p align="center">
  <b>100% Offline On-Device PS5 Supplementary Chinese Subtitles &amp; Native 4K Scaleform/GFx HUD for GTA VI (C++20)</b>
</p>

<p align="center">
  <a href="README.md">简体中文</a> | <b>English</b> ·
  <a href="https://github.com/vyouweiyou/ViceHUD-Native/releases">Releases</a> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="https://github.com/vyouweiyou/ViceHUD-TV">Unmodified PS5 Android TV Edition (ViceHUD-TV)</a>
</p>

![ViceHUD Native v0.10.1 In-Game Screenshot](docs/images/vicehud-native-v0101-ingame.jpg)
*Real PS5 4K capture: centered offline native gamepad settings menu (DualSense touchpad left-swipe), live police radio preview on the left, and live bilingual scrolling lyrics on the right.*

---

## Overview

**ViceHUD Native** runs entirely on a jailbroken PS5 as a standalone payload (`ViceHUD-Native.elf`). Instead of audio fingerprinting, it reads live GTA VI audio-engine playback events and clocks directly from game memory and renders `1,262,119` supplementary cues natively on the 4K Scaleform/GFx stage:

- **100% Offline On-Device**: No PC, no capture card, no internet, works on any standard TV/monitor with zero impact on HDR or VRR.
- **~68 MB Total Footprint**: Event-driven lookup against a compact compressed index (`vicehud.vhi` + `vicehud_banks.vhb`), eliminating multi-gigabyte audio fingerprint databases.
- **Native 4K Offline Gamepad Menu**: Swipe **left on the DualSense touchpad** in-game to adjust layouts, font scales, modes, and thresholds with live side previews (includes input leak suppression and a 0.5 s anti-lockout watchdog). An optional LAN Web UI (`:10271`) is also built in.

> 💡 **Using an unmodified (non-jailbroken) PS5?** Check out the sibling project [**ViceHUD-TV**](https://github.com/vyouweiyou/ViceHUD-TV) for Android smart monitors using HDMI PCM audio capture.

---

## Quick Start (Players)

### 1. Choose Your Download from [Releases](https://github.com/vyouweiyou/ViceHUD-Native/releases)

Plugin ELF versions and subtitle database versions are managed independently:

| Scenario | Recommended File | Size | Notes |
| :--- | :--- | :--- | :--- |
| **First-time install** | `ViceHUD-Native-v0.10.2-PS5.zip` | ~68 MB | Full bundle: ELF + compressed 4-library index + guide |
| **Upgrade from `v0.5.x–v0.10.1`** | `ViceHUD-Native.elf` | ~1.7 MB | **Drop-in ELF upgrade** — no need to re-upload the database |
| **Database only** | `ViceHUD-DB-2026.12.7.zip` | ~66 MB | Standalone index (`VHUD01LE` / `VHB1`, Veyra `2026.12.7`) |

### 2. Install & Run

1. **Copy the subtitle index to PS5 internal storage (once only)**:
   ```text
   /data/vicehud/vicehud.vhi
   /data/vicehud/vicehud_banks.vhb
   ```
2. **Load `ViceHUD-Native.elf`** via your preferred PS5 payload loader after entering GTA VI. A bottom toast **`ViceHUD Native v0.10.2 已启动 · 触摸板向左滑打开设置`** confirms it is active.
3. **Configure in-game**:
   - **Offline Gamepad Menu**: Single-finger **left swipe on the DualSense touchpad** (`L1/R1` switch tabs, `D-Pad` navigate/adjust, `Triangle` reset defaults, `Circle` or left swipe to save & close).
   - **Optional LAN Web UI**: Open `http://<PS5-LAN-IP>:10271/` from any phone or PC on the same network; changes hot-reload immediately and persist to `/data/vicehud/config.ini`.
   - **Clean Unload**: Click **Safe Exit** in the Web UI or create an empty file `/data/vicehud/stop` to remove hooks and exit within 1 second.

---

## Compatibility Matrix

| Game / Title ID | Build | Status | Notes |
| :--- | :--- | :--- | :--- |
| GTA VI `PPSA38500` | `01.002.001` | ✅ Live-verified | Full support |
| GTA VI `PPSA38500` | `01.003.001` | ✅ Live-verified | Auto-detected by the same ELF |
| GTA VI `PPSA01547` | `01.002.001` / `01.003.001` | 🧪 Experimental | Auto-detected via read-only code signature |
| Other same-layout `PPSA*` SKUs | `01.002.001` / `01.003.001` | 🧪 Experimental | Works out of the box if binary layout matches |
| Unmapped future builds (`01.004+`) | N/A | 🛡️ Safe refusal | Signature check aborts cleanly without patching memory |

- **Coexistence**: Built-in LeonidaLoader startup timing gate and hook chaining (verified on `01.002.001`; note that upstream LeonidaLoader itself does not support `01.003.001`).
- **Logs**: Runtime diagnostics are written to `/data/vicehud/vicehud.log` (capped at 512 KB).

---

## Building from Source (Developers)

### 1. Desktop Core & Regression Tests (Windows / Linux)

- **Default offline test suite (17 CTest cases — matches GitHub Actions CI, no external database required)**:
  ```bash
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVICEHUD_LOCAL_CATALOG=OFF
  cmake --build build --config Release
  ctest --test-dir build -C Release --output-on-failure
  ```
- **Full suite (20 CTest cases — adds local `local/vicehud.vhi` and adjacent Veyra `2026.12.7` dataset verification)**:
  ```bash
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVICEHUD_LOCAL_CATALOG=ON
  cmake --build build --config Release
  ctest --test-dir build -C Release --output-on-failure
  ```

### 2. PS5 Standalone Payload (`ps5-payload-sdk` + `llvm-mingw`)

```powershell
$env:LLVM_MINGW_BIN  = "path\to\llvm-mingw\bin"
$env:PS5_PAYLOAD_SDK = "path\to\ps5-payload-sdk"

# Optional: rebuild embedded dual-build game stubs if card_stub.c / sub_stub.c / pad_stub.c changed
python ps5/gen_card_stub.py

# Compile & link build-ps5/ViceHUD-Native.elf
powershell -ExecutionPolicy Bypass -File ps5/build_ps5.ps1
```

### 3. Rebuild Compressed Subtitle Databases from Veyra SQLite (Optional)

```powershell
python tools/build_index.py
python tools/build_banks.py
python tools/gen_track_metadata.py path\to\music\tracks.sqlite
```

---

## Credits & License

- Four-library Chinese subtitles and timestamps originate from [Veyra-LocalizationPlus](https://github.com/liusihang/Veyra-LocalizationPlus) (`2026.12.7` dataset).
- PS5 payload toolchain powered by [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk).
- Bundled inflate sources follow the [zlib License](third_party/zlib/LICENSE); test JSON headers follow the MIT License.
- Source code in this repository is licensed under the [**MIT License**](LICENSE).

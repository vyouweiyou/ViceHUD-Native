# Changelog

All notable changes to **ViceHUD Native** are documented in this file.

> **Database Compatibility**: Releases `v0.5.3` through `v0.10.2` share the same compressed subtitle index schema (`VHUD01LE` / `VHB1`, built from Veyra-LocalizationPlus `2026.12.7`). Upgrading the plugin ELF does **not** require re-uploading `vicehud.vhi` or `vicehud_banks.vhb`.

---

## [v0.10.2] - 2026-12-26

### Added
- **Lyrics Behavior During Story Dialogue (`lyrics_hide_on_story`)**: Added a dedicated setting in both the in-game native 4K menu (`滚动歌词 → 剧情对白时歌词`) and LAN Web UI. Defaults to **Keep Visible (`保持显示`)** so lyrics no longer flicker on and off during phone calls or in-car conversations while native bottom subtitles remain strictly yielded to story dialogue; optional **Auto-Hide (`自动避让`)** mode includes a 2.5 s debounce cooldown.
- **Dynamic Shortcut Hint in Startup Toast**: Startup confirmation now displays the currently configured menu trigger (e.g., `ViceHUD Native v0.10.2 已启动 · 触摸板向左滑打开设置`), omitted cleanly when shortcuts are disabled.

### Fixed
- **Missing "Next Line" Lyrics After Switching Radio Stations**: Replaced the unreserved slot lookup in `update_scrolling_lyrics()` with a two-pass reservation-mask virtual pool allocator (`assign_lyric_pool_slots()`), preventing `cur` and `nxt` from colliding on the same free slot during station switches, mid-song tune-ins, or 2-row mode. Covered by 4 new regression cases in `tests/test_config.cpp`.
- **2.5-Second Startup Delay Before Lyrics Appeared**: Tracked the startup toast's subtitle ID in `own_id` so `inspect_sub_mgr()` no longer misclassifies our own toast as a main-story subtitle and stalls the WavePool/lyrics loop on launch; also avoided waiting 20 s for an unused `/data/leonida` directory on `01.003.001`.
- **Passenger-Seat Audio Ducking Dropouts**: Lowered passenger radio lane gain threshold to `0.015` and kept the locked station active while present in `RadioMgr + 0x980` so phone-call audio ducking does not cut out passenger lyrics.
- **Clearer 3-Row / 2-Row Menu Label**: Renamed the toggle label from `显示上一句` to **`歌词排数模式`** (`三排 (含上一句)` / `双排 (当前+下一句)`) in both the native menu and Web UI (preserving `lyrics_show_prev` config compatibility).

---

## [v0.10.1] - 2026-12-26

### Added
- **Experimental Multi-Region SKU Auto-Detection**: Removed the hardcoded `PPSA38500` Title ID check in `find_gta6_pid()`. The payload now scans PS5 `PPSA*` `eboot.bin` processes and verifies the read-only `PLAYER_PED_ID` code signature via `detect_game_profile()`, adding experimental support for `PPSA01547` and other same-layout regional GTA VI packages (while silently skipping unrelated games and refusing unsupported builds).
- **Independent NPC Subtitle Off Toggle**: Extended `npc_max_lines` to `0 (Off) / 1 (Recommended) / 2` across the in-game native 4K gamepad menu, LAN Web UI, and `/data/vicehud/config.ini` (also honors community `npc_enabled=0`). Disabling NPC lines preserves the configured `npc_min_gain` threshold and never blocks police or radio DJ subtitles.

### Fixed
- Fixed a Web UI JavaScript fallback (`c.npc_max_lines || 1`) that prevented `0` from rendering as selected after saving.

---

## [v0.10.0] - 2026-12-26

### Added
- **In-Game Pure-Offline Native 4K Gamepad Settings Menu**: Added `pad_stub.c` (184 B `scePadReadState` hook with 30-frame / ~0.5 s anti-lockout watchdog) and `native_menu.h`.
  - Default trigger: single-finger **Left swipe on DualSense touchpad** (configurable to Right / Up / Down swipe, `L1+R1+Down`, or Off).
  - 4 tabs (`通用 / 滚动歌词 / 警务面板 / NPC与灵敏度`) with live left police card + right scrolling lyrics previews, proportional scrollbar, dimmed next-row scroll peek, and input leak suppression while open.
  - Hot-syncs seamlessly with `/data/vicehud/config.ini` and the LAN Web Settings UI.

### Fixed
- **Passenger-Seat Radio & Lyrics**: Replaced the invalid vehicle pointer dereference with `RadioMgr + 0x980` active streaming slot + `MixerSnapshot` lane gain resolution plus 1.5 s hysteresis, fixing missing lyrics/DJ commentary and intermittent fade-out flicker when riding in the passenger seat while an AI partner drives.

---

## [v0.9.0] - 2026-12-25

### Added
- **Single-ELF Dual-Build Support**: Auto-detects both GTA VI **`01.002.001`** and **`01.003.001`** at runtime via read-only signature probing (`game_profile.h`).
- **Built-in LAN Web Settings UI (`:10271`)**: Zero-dependency HTTP control panel with real-time hot-reload, proportional font/card scaling (`0.80x–2.50x`), one-click reset, and safe shutdown.
- **Public MIT Open-Source Release** on GitHub.

### Fixed
- Fixed missing radio DJ banter, talkshow, and commercial subtitles after songs end (e.g., VCRR).
- Improved scrolling lyrics viewport, next-line readability, and added toggle for previous-line display.
- Improved noisy-crowd NPC arbitration (active-speaker lock & dwell hysteresis) and fixed occasional trailing-character clipping on bottom subtitles / startup toast.
- Improved LeonidaLoader startup coexistence gating and added audio-pause freeze protection.

---

## [v0.7.1] - 2026-12-21

### Added
- **Continuous Scrolling Bilingual Lyrics**: Smooth `EaseOutCubic` time-driven animation (30/40/60 FPS compatible) with `scrollRect` viewport clipping and 5-slot virtual recycling.
- **Song & Native Station Banner**: Fade-in display of song title, artist, and localized in-game radio station name (stripping RAGE GXT2 inline tags).
- **Dual-Mode Tactical Police Panel**: Tactical mode (slide-in, push-down, fade-out, severity-coded status bar, target-lost breathing alert) alongside Basic smoke-strip mode.
- **Local Configuration Persistence**: Auto-generates `/data/vicehud/config.ini`.

### Fixed
- Fixed missing subtitles on select talk-radio shows and premature lyrics fade-out during short vocal pauses.

---

## [v0.5.3] - 2026-12-19

### Added
- Initial standalone offline PS5 payload (`ViceHUD-Native.elf`) with 4-library compressed index (`1,262,119` cues), native 4K Scaleform/GFx police strips, right-side bilingual lyrics, and native bottom subtitle bar integration with automatic story-subtitle avoidance.

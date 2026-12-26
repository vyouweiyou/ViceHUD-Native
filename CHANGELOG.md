# Changelog

All notable changes to **ViceHUD Native** are documented in this file.

> **Database Compatibility**: Releases `v0.5.3` through `v0.10.1` share the same compressed subtitle index schema (`VHUD01LE` / `VHB1`, built from Veyra-LocalizationPlus `2026.12.7`). Upgrading the plugin ELF does **not** require re-uploading `vicehud.vhi` or `vicehud_banks.vhb`.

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

import json
import sqlite3
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_DB = ROOT.parent / "GameSub-TV-Data/veyra-db/staged-2026.12.7/GameSub/music/tracks.sqlite"
DB_PATH = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_DB
OUT_PATH = ROOT / "ps5/track_metadata.h"


def c_escape(s: str) -> str:
    return (
        s.replace("\\", "\\\\")
         .replace('"', '\\"')
         .replace("\r", " ")
         .replace("\n", " ")
         .strip()
    )


def main() -> None:
    conn = sqlite3.connect(f"file:{DB_PATH.as_posix()}?mode=ro", uri=True)
    rows = conn.execute("SELECT id, title, info FROM tracks").fetchall()
    conn.close()

    entries = []
    for tid_hex, full_title, info_json in rows:
        tid = int(tid_hex, 16)
        d = json.loads(info_json) if info_json else {}
        title = (d.get("display_title") or d.get("title") or "").strip()
        artist = (d.get("artist") or "").strip()
        if not title and full_title:
            title = full_title.strip()
        entries.append((tid, title, artist))

    entries.sort(key=lambda x: x[0])

    lines = [
        "#pragma once",
        "// Auto-generated from tracks.sqlite (798 GTA VI music tracks).",
        "// Sorted by uint32_t track_id for O(log N) lookup.",
        "#include <algorithm>",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "struct TrackMeta {",
        "    uint32_t track_id;",
        "    const char* title;",
        "    const char* artist;",
        "};",
        "",
        f"static constexpr TrackMeta kTrackMeta[{len(entries)}] = {{",
    ]
    for tid, title, artist in entries:
        lines.append(f'    {{0x{tid:08x}u, "{c_escape(title)}", "{c_escape(artist)}"}},')
    lines += [
        "};",
        "",
        "inline const TrackMeta* find_track_meta(uint32_t track_id) {",
        "    auto beg = kTrackMeta;",
        f"    auto end = kTrackMeta + {len(entries)};",
        "    auto it = std::lower_bound(beg, end, track_id,",
        "        [](const TrackMeta& m, uint32_t id) { return m.track_id < id; });",
        "    if (it != end && it->track_id == track_id) return it;",
        "    return nullptr;",
        "}",
        "",
    ]

    OUT_PATH.write_text("\n".join(lines), encoding="utf-8")
    print(f"Wrote {OUT_PATH} ({len(entries)} entries, {OUT_PATH.stat().st_size} bytes)")


if __name__ == "__main__":
    main()

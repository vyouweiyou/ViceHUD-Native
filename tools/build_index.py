"""Build an offline, block-compressed ViceHUD index from read-only local databases."""
import argparse
from collections import defaultdict
from contextlib import closing
from itertools import groupby
import json
from pathlib import Path
import sqlite3
import struct
import tempfile
import zlib

from audit_keys import DB, ROOT, one

KINDS = ("police", "npc", "radio", "music")
HEADER = struct.Struct("<8sIIII")
U32 = struct.Struct("<I")
LIMIT = 256 * 1024


def db(folder, pattern):
    return closing(sqlite3.connect(one(folder, pattern), uri=True))


def field(value):
    data = (value or "").encode("utf-8")
    if b"\0" in data:
        raise ValueError("Embedded NUL")
    return struct.pack("<H", len(data)) + data


def mappings(root):
    candidates = defaultdict(set)
    with db(root/"police","unified.tracks.sqlite") as c:
        for src, dst in c.execute("SELECT source_asset_id,canonical_source_id FROM source_aliases WHERE source_asset_id<>canonical_source_id"):
            candidates["0"+src].add(dst)
    with db(root/"npc","fingerprints.sqlite") as c:
        for raw, in c.execute("SELECT info FROM tracks"):
            data = json.loads(raw)
            for voice in data.get("voice_hashes") or []:
                if int(voice,16):
                    candidates["1"+voice].add(data["bank"])
    with db(root/"music","tracks.sqlite") as c:
        for asset, raw in c.execute("SELECT id,info FROM tracks"):
            for key in (asset,(json.loads(raw).get("game_recording") or {}).get("sound_hash")):
                if key and len(key)==8 and int(key,16):
                    candidates["3"+key].add(asset)
    return candidates


def compile_index(root, out):
    links = mappings(root)
    conflicts = {k:sorted(v) for k,v in links.items() if len(v)!=1}
    if conflicts:
        raise ValueError(f"Ambiguous metadata: {conflicts}")
    directory = bytearray(field("Veyra-2026.12.7"))
    for key, values in sorted(links.items()):
        directory.extend(field(key)+field(next(iter(values))))
    blocks = 0
    block = bytearray()
    first = None
    stats = dict(alias_counts={k:sum(x.startswith(str(i)) for x in links)
                               for i,k in enumerate(KINDS)},channels={})
    out.write(bytes(HEADER.size))

    def flush():
        nonlocal blocks
        if not block:
            return
        packed = zlib.compress(block,6)
        directory.extend(field(first)+struct.pack("<II",len(packed),len(block)))
        out.write(packed)
        blocks += 1
        block.clear()

    for i,kind in enumerate(KINDS):
        info = dict(assets=0,cues=0,empty_zh=0,untranslated=[])
        stats["channels"][kind] = info
        with db(root/kind,"*subtitles.zh-Hans.sqlite") as c:
            rows = c.execute("SELECT audio_id,a,b,speaker,zh,src FROM subtitle_cue ORDER BY audio_id,a,b")
            for asset, group in groupby(rows, lambda row:row[0]):
                key = str(i)+asset
                cues = bytearray()
                previous = count = translated = 0
                for _,a,b,role,text,src in group:
                    start,end = round(a*1000),round(b*1000)
                    if not asset or a<0 or start<previous or end<=start:
                        raise ValueError(f"Invalid timeline {kind} {asset} {start}..{end}")
                    previous = end
                    if not text or not text.strip():
                        text = ""
                        info["empty_zh"] += 1
                    else:
                        translated += 1
                    cues.extend(struct.pack("<II",start,end)+field(role)+field(text)+field(src))
                    count += 1
                if not translated:
                    info["untranslated"].append(asset)
                record = field(key)+U32.pack(count)+cues
                if len(record)>LIMIT:
                    raise ValueError(f"Oversized track {asset}")
                if len(block)+len(record)>LIMIT:
                    flush()
                if not block:
                    first=key
                block.extend(record)
                info["assets"]+=1
                info["cues"]+=count
        flush()
        print(kind,info,flush=True)
    out.write(directory)
    stats.update(blocks=blocks,bytes=out.tell(),directory_bytes=len(directory))
    out.seek(0)
    out.write(HEADER.pack(b"VHUD01LE",len(directory),zlib.crc32(directory),blocks,len(links)))
    return stats


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--db",type=Path,default=DB)
    parser.add_argument("--output",type=Path,default=ROOT/"local/vicehud.vhi")
    args=parser.parse_args()
    if args.output.suffix!=".vhi":
        parser.error("Expected .vhi output")
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as work:
        temp=Path(work)/"catalog.vhi"
        with temp.open("wb") as out:
            report=compile_index(args.db,out)
        temp.replace(args.output)
    args.output.with_suffix(".json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf8")
    print(report["bytes"],"bytes in",report["blocks"],"blocks")

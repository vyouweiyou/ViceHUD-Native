"""Offline catalog audit, never reads a game archive or writes to the source databases."""
from pathlib import Path
from collections import Counter, defaultdict
import sqlite3
import json
import sys

ROOT = Path(__file__).resolve().parents[1]
DB = ROOT.parent / "GameSub-TV-Data/veyra-db/staged-2026.12.7/GameSub"
WORK = ROOT.parent / "gta6-rebuild/work"


def one(folder, pattern):
    file, = folder.rglob(pattern)
    return file.resolve().as_uri() + "?mode=ro"


def summarize(groups):
    conflicts = {k: v for k,v in groups.items() if len(v)>1}
    first = min(conflicts, default=None)
    return dict(keys=len(groups), ambiguous=len(conflicts),
                affected_ids=sum(map(len,conflicts.values())),
                example=[first,sorted(conflicts[first])[:2]] if first is not None else None)


def audit(folder, kind):
    path = one(folder,"fingerprints.sqlite" if kind=="npc" else "*tracks.sqlite")
    c = sqlite3.connect(path,uri=True)
    c.execute("ATTACH DATABASE ? AS subs",(one(folder,"*subtitles.zh-Hans.sqlite"),))
    c.execute("PRAGMA query_only=ON")
    def count(sql):
        return c.execute(sql).fetchone()[0]
    stats = dict(tracks=count("SELECT count(*) FROM tracks"),
                 subtitles=count("SELECT count(distinct audio_id) FROM subs.subtitle_cue"))
    if kind=="police":
        stats.update(
            aliases=count("SELECT count(*) FROM source_aliases"),
            remapped=count("SELECT count(*) FROM source_aliases WHERE source_asset_id<>canonical_source_id"),
            canonical=count("SELECT count(distinct canonical_source_id) FROM source_aliases"),
            no_cue=count("""SELECT count(*) FROM source_aliases a WHERE NOT EXISTS
                (SELECT 1 FROM subs.subtitle_cue s WHERE s.audio_id=a.canonical_source_id)"""),
            no_alias_target=count("""SELECT count(*) FROM (SELECT audio_id FROM subs.subtitle_cue
                EXCEPT SELECT canonical_source_id FROM source_aliases)"""),
            track_alias_mismatch=count("""SELECT count(*) FROM reference_sources r LEFT JOIN source_aliases a
                ON a.source_asset_id=r.source_asset_id WHERE a.canonical_source_id IS NOT r.canonical_source_id"""))
        groups=defaultdict(set)
        for source, canon in c.execute("""SELECT source_asset_id,canonical_source_id FROM source_aliases
                WHERE source_asset_id GLOB '*_s[0-9][0-9][0-9][0-9][0-9]'"""):
            groups[source[:-7]].add(canon)
        stats["ordinal_groups"]=summarize(groups)
        stats["suffix_rows"]=count("SELECT count(*) FROM source_aliases WHERE source_asset_id GLOB '*_s[0-9][0-9][0-9][0-9][0-9]'")
        stats["stream_only_collisions"]=count("""SELECT count(*) FROM
            (SELECT substr(source_asset_id,instr(substr(source_asset_id,7),'_')+7,8) stream
             FROM source_aliases GROUP BY stream HAVING count(distinct canonical_source_id)>1)""")
    else:
        cues={a for a, in c.execute("SELECT DISTINCT audio_id FROM subs.subtitle_cue")}
        ids=set()
        counts=Counter()
        keys=defaultdict(lambda:defaultdict(set))
        for asset,raw in c.execute("SELECT id,info FROM tracks"):
            ids.add(asset)
            data=json.loads(raw)
            if kind=="music":
                rec=data.get("game_recording") or {}
                if rec.get("hash")==asset:
                    counts["verified_hash"]+=1
                for item in rec.get("audio") or []:
                    if item.get("stream"):
                        keys["stream"][item["stream"]].add(asset)
                continue
            if asset.startswith("audio_snapmatic_"):
                counts["snapmatic"]+=1
                continue
            bank,stream=data.get("bank"),data.get("stream_id")
            if not bank or not stream:
                counts["missing_fields"]+=1
                continue
            stem=kind=="radio" and data.get("layout")=="stem"
            parent=str(data.get("parent_stream_id"))+"_" if stem else ""
            counts["stem" if stem else "speech"]+=1
            counts["reconstructed" if asset==f"audio_{bank}_{parent}{stream}" else "mismatch"]+=1
            keys["stream"][stream].add(asset)
            keys["bank_stream"][bank+"_"+stream].add(asset)
            for field in ["trackid_effective","context_hash","container_hash"]:
                val=data.get(field)
                if val is not None:
                    keys[field][str(val)].add(asset)
        stats.update(no_cue=len(ids-cues), no_track=len(cues-ids), **counts)
        stats["groups"]={name:summarize(group) for name,group in keys.items()}
    c.close()
    return stats


if __name__=="__main__":
    root=Path(sys.argv[1]) if len(sys.argv)>1 else DB
    work=Path(sys.argv[2]) if len(sys.argv)>2 else WORK
    summary={}
    for tree in ("base_tree","update_tree"):
        rows=json.loads((work/(tree+".json")).read_text(encoding="utf-8-sig"))["entries"]
        summary[tree]={r["path"]:r.get("size") for r in rows if "audio" in r["path"].lower()}
    for kind in ("npc","music","radio","police"):
        summary[kind]=audit(root/kind,kind)
    print(json.dumps(summary,ensure_ascii=False,indent=2))

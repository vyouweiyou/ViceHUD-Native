"""Resolve candidate Veyra keys from offline metadata only. No cross-build inference."""
import json
import re
import sqlite3
import sys
from contextlib import closing
from audit_keys import DB, one


def resolve(root, kind, *, bank=None, stream=None, ordinal=None, parent=None, recording=None):
    def reject(reason):
        return {"status":reason}
    def hex8(value):
        return isinstance(value,str) and re.fullmatch("[0-9a-f]{8}",value)
    if kind not in ("police","npc","radio","music"):
        return reject("unknown_kind")
    if kind=="music":
        if not hex8(recording) or any(x is not None for x in (bank,stream,ordinal,parent)):
            return reject("require_recording_hash")
        asset=recording
    else:
        if not isinstance(bank,str) or not re.fullmatch("[1-9a-f][0-9a-f]{0,15}",bank) or not hex8(stream):
            return reject("require_bank_and_stream")
        if recording is not None or (parent is not None and (kind!="radio" or not hex8(parent))):
            return reject("invalid_fields")
        if ordinal is not None and (type(ordinal)!=int or not 0<=ordinal<=99999):
            return reject("invalid_ordinal")
        asset="audio_"+bank+"_"+(parent+"_" if parent else "")+stream
    folder=root/kind
    path=one(folder,"fingerprints.sqlite" if kind=="npc" else "*tracks.sqlite")
    with closing(sqlite3.connect(path,uri=True)) as c:
        if kind=="police":
            entries=c.execute("""SELECT source_asset_id,canonical_source_id FROM source_aliases
                WHERE source_asset_id=? OR source_asset_id GLOB ?""",
                (asset,asset+"_s[0-9][0-9][0-9][0-9][0-9]")).fetchall()
            if any(src!=asset for src,_ in entries):
                if ordinal is None:
                    return reject("require_ordinal")
                entries=[row for row in entries if row[0]==asset+f"_s{ordinal:05d}"]
            if len(entries)!=1:
                return reject("unknown_or_ambiguous")
            asset=entries[0][1]
        else:
            rows=c.execute("SELECT info FROM tracks WHERE id=?",(asset,)).fetchall()
            if len(rows)!=1:
                return reject("unknown_or_ambiguous")
            info=json.loads(rows[0][0])
            if kind=="music":
                if (info.get("game_recording") or {}).get("hash")!=asset:
                    return reject("unverified_recording")
            else:
                if info.get("bank")!=bank or info.get("stream_id")!=stream:
                    return reject("metadata_mismatch")
                if ordinal is not None and str(info.get("stream_index"))!=str(ordinal):
                    return reject("ordinal_mismatch")
                if kind=="radio" and (info.get("layout")=="stem")!=(parent is not None):
                    return reject("layout_mismatch")
                if parent is not None and info.get("parent_stream_id")!=parent:
                    return reject("parent_mismatch")
    with closing(sqlite3.connect(one(folder,"*subtitles.zh-Hans.sqlite"),uri=True)) as c:
        count=c.execute("SELECT count(*) FROM subtitle_cue WHERE audio_id=? AND length(trim(zh))>0",(asset,)).fetchone()[0]
    if not count:
        return reject("no_translation")
    return dict(status="catalog_match",kind=kind,asset=asset,cues=count)


if __name__=="__main__":
    for line in sys.stdin:
        try:
            result=resolve(DB,**json.loads(line))
        except (TypeError,ValueError):
            result={"status":"invalid_input"}
        print(json.dumps(result))

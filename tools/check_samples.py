"""Read only two local records. Keep translations outside the repository index."""
import json
import sqlite3
import subprocess
import sys
from pathlib import Path
from resolve_key import resolve

base = Path(__file__).resolve().parents[1]
db = Path(sys.argv[1]) if len(sys.argv)>1 else base.parent/"GameSub-TV-Data/veyra-db/staged-2026.12.7/GameSub"
exe = Path(sys.argv[2]) if len(sys.argv)>2 else base/"build/Release/replay.exe"
out = base/"local"
out.mkdir(exist_ok=True)
ids = [resolve(db,"police",bank="f2ee000",stream=stream)["asset"]
       for stream in ("000194e5","01413bd2")]
assert ids == ["audio_f2ee000_000194e5","audio_f2ee000_01413bd2"]
tsv = ["asset\tkind\tstart_ms\tend_ms\trole\ttext"]
expected = {}
police = db/"police"
def connect(name):
    path, = police.rglob(name)
    return sqlite3.connect(path.resolve().as_uri()+"?mode=ro",uri=True)

tracks = connect("unified.tracks.sqlite")
meta = connect("police-metadata.sqlite")
for asset in ids:
    pairs = tracks.execute("SELECT DISTINCT canonical_source_id FROM reference_sources WHERE source_asset_id=?", (asset,)).fetchall()
    if pairs != [(asset,)]:
        raise ValueError(f"Missing or ambiguous mapping for {asset}: {pairs}")
    (raw,), = meta.execute("SELECT metadata_json FROM audio_metadata WHERE asset_id=?", (asset,))
    confirmed = json.loads(raw)["confirmed"]
    assert "f5b5d186" in confirmed["native_rule_hashes"]
    assert any(e["event_id"]==179 for e in confirmed["events"])
tracks.close()
meta.close()
for kind in ("music","radio","npc","police"):
    path, = (db/kind).rglob("*subtitles.zh-Hans.sqlite")
    con = sqlite3.connect(path.resolve().as_uri()+"?mode=ro",uri=True)
    print(kind,*con.execute("SELECT count(*),count(distinct audio_id) FROM subtitle_cue").fetchone())
    if kind=="police":
        for asset in ids:
            (start,end,speaker,zh), = con.execute(
                "SELECT a,b,speaker,zh FROM subtitle_cue WHERE audio_id=?", (asset,))
            assert zh and start==0 and end>0
            expected[asset]=zh
            tsv.append("\t".join([asset,kind,str(round(start*1000)),str(round(end*1000)),speaker or "",zh]))
    con.close()
assert len(set(expected.values()))==2
events=[]
for i,asset in enumerate([*ids,ids[0]],1):
    for state in ["playing","stopped"]:
        events.append(dict(seq=len(events)+1,session=1,kind="police",instance=i,asset=asset,
                           position_ms=0,state=state,story="hidden",audible="yes"))
t,j=out/"sample.tsv",out/"sample.jsonl"
t.write_text("\n".join(tsv)+"\n",encoding="utf8")
j.write_text("".join(json.dumps(e)+"\n" for e in events),encoding="utf8")
p=subprocess.run([exe,t,j],check=True,capture_output=True)
rows=[json.loads(x) for x in p.stdout.splitlines()]
assert len(rows)==len(events)
for event,row in zip(events,rows):
    action,=row["actions"]
    assert action["instance"]==event["instance"] and action["asset"]==event["asset"]
    if event["state"]=="playing":
        assert action["op"]=="submit" and action["text"]==expected[event["asset"]]
    else:
        assert action["op"]=="withdraw"
(out/"result.jsonl").write_bytes(p.stdout)
print("PASS local SQLite A-B-A / synthetic playback")

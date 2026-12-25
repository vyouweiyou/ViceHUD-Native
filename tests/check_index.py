"""Offline integration test for the VHI reader. --full also compares every source row."""
import sys
from pathlib import Path
from contextlib import closing
import json
import sqlite3
import struct
import subprocess
import tempfile
import zlib
import shutil
from itertools import zip_longest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from audit_keys import DB,ROOT,one

exe=Path(sys.argv[1])
path=ROOT/"local/vicehud.vhi"
kinds=["police","npc","radio","music"]
def connect(kind):
    return closing(sqlite3.connect(one(DB/kind,"*subtitles.zh-Hans.sqlite"),uri=True))

def rows(stream):
    stream.seek(24)
    while True:
        obj=zlib.decompressobj()
        raw=bytearray()
        while not obj.eof:
            data=stream.read(8192)
            if not data:
                raise ValueError("truncated block")
            raw.extend(obj.decompress(data))
        stream.seek(-len(obj.unused_data),1)
        at=0
        def num(size=4):
            nonlocal at
            v=struct.unpack_from("<I" if size==4 else "<H",raw,at)[0]
            at+=size
            return v
        def field():
            nonlocal at
            n=num(2)
            at+=n
            return raw[at-n:at].decode()
        while at<len(raw):
            key=field()
            for _ in range(num()):
                yield (key,num(),num(),field(),field(),field())
        if stream.tell()==directory:
            return

def source():
    for i,kind in enumerate(kinds):
        with connect(kind) as db:
            for a,start,end,role,zh,src in db.execute(
                    "SELECT audio_id,a,b,speaker,zh,src FROM subtitle_cue ORDER BY audio_id,a,b"):
                yield (str(i)+a,round(start*1000),round(end*1000),role or "",
                       zh if zh and zh.strip() else "",src or "")

with path.open("rb") as f:
    magic,size,crc,blocks,links=struct.unpack("<8sIIII",f.read(24))
    directory=path.stat().st_size-size
    if "--full" in sys.argv:
        for n,(raw,expected) in enumerate(zip_longest(rows(f),source()),1):
            if raw!=expected:
                raise ValueError(f"source row mismatch at {n}")
        print("Matched source records:",n)

result=json.loads(subprocess.check_output([exe,"--verify",path]))
assert result==dict(cues=1262119,tracks=1154544),result
events=[]
checks=[]
def emit(kind,asset,ms=0,state="playing",i=1):
    events.append(dict(seq=len(events)+1,session=1,instance=i,kind=kind,asset=asset,
                       position_ms=ms,state=state,story="hidden",audible="yes"))

def sample(kind,alias,canonical):
    with connect(kind) as db:
        start,end,text,original=db.execute(
            "SELECT a,b,zh,src FROM subtitle_cue WHERE audio_id=? ORDER BY a LIMIT 1",(canonical,)).fetchone()
    checks.append((len(events),canonical,text,original,round(end*1000)-round(start*1000)))
    emit(kind,alias,round(start*1000))
    emit(kind,alias,state="stopped")

for a in ["audio_f2ee000_000194e5","audio_f2ee000_01413bd2","audio_f2ee000_000194e5",
          "audio_2ebc1000_162e4d7a_s01358","audio_2ebc1000_162e4d7a_s01359"]:
    sample("police",a,a)
sample("police","audio_108d3f000_0610020b","audio_953f8000_0610020b")
sample("npc","voice/1464f868/008ad557","audio_306966000_008ad557")
radio="audio_1d154d000_00000000_18c39e4a"
sample("radio",radio,radio)
sample("music","019de834","019de834")
sample("music","4ecc4f4e","019de834")
emit("police","audio_2ebc1000_162e4d7a")
emit("npc","voice/ffffffff/008ad557")
with connect("music") as db:
    t=db.execute("SELECT min(a) FROM subtitle_cue WHERE audio_id='2e2e5a90'").fetchone()[0]
emit("music","2e2e5a90",round(t*1000))
emit("music","4ecc4f4e",14470)
emit("police","audio_f2ee000_000194e5",i=2)
emit("police","audio_f2ee000_000194e5",state="stopped",i=2)
emit("music","019de834",14471)
emit("music","019de834",state="stopped")
with tempfile.TemporaryDirectory() as folder:
    file=Path(folder)/"events.jsonl"
    file.write_text("".join(json.dumps(e)+"\n" for e in events),encoding="utf8")
    output=subprocess.check_output([exe,path,file])
    log=[json.loads(line) for line in output.splitlines()]
    assert len(log)==len(events)
    for i,canonical,text,original,duration in checks:
        action,=log[i]["actions"]
        assert (action["asset"],action["text"],action["original"],action["remaining_ms"])==(
            canonical,text,original or "",duration)
        assert log[i+1]["actions"][0]["op"]=="withdraw"
    assert [r["reason"] for r in log[-8:-5]]==["unknown_asset","unknown_asset","no_translation"]
    assert not any(r["actions"] for r in log[-8:-5])
    assert log[-3]["actions"][-1]["asset"]=="019de834" and not log[-2]["actions"]
    assert log[-1]["actions"][0]["op"]=="withdraw"
    bad=Path(folder)/"bad.vhi"
    shutil.copyfile(path,bad)
    for pos in [0,directory,26]:
        with bad.open("r+b") as f:
            f.seek(pos)
            byte=f.read(1)
            f.seek(pos)
            f.write(bytes([byte[0]^1]))
        assert subprocess.run([exe,"--verify",bad],capture_output=True).returncode==1
        with bad.open("r+b") as f:
            f.seek(pos)
            f.write(byte)
    bad.write_bytes(b"VHUD01LE")
    assert subprocess.run([exe,"--verify",bad],capture_output=True).returncode==1
    (ROOT/"local/index-events.jsonl").write_bytes(file.read_bytes())
    (ROOT/"local/index-replay.jsonl").write_bytes(output)
print("PASS",result,"lookup, preemption, gaps, invalid input")

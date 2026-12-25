import json
import subprocess
import sys
import tempfile
from pathlib import Path

exe, case = sys.argv[1:]
catalog = Path(__file__).with_name("demo.tsv").read_bytes()

def e(asset="A", ms=0, i=1, **kw):
    row = dict(asset="test/"+asset, position_ms=ms, instance=i, session=1,
               kind=dict(N="npc", R="radio", M="music").get(asset, "police"),
               audible="yes", story="hidden", state="playing")
    return row | kw

def run(rows, data=catalog, bad=False, *, full=False, stub=False):
    with tempfile.TemporaryDirectory() as folder:
        t = Path(folder)/"catalog.tsv"
        j = Path(folder)/"events.jsonl"
        t.write_bytes(data)
        j.write_text("\n".join(json.dumps({"seq":n} | row) for n,row in enumerate(rows)),encoding="utf8")
        p = subprocess.run([exe,t,j,*(["--ps5-stub"] if stub else [])],capture_output=True)
        if bad:
            assert p.returncode == 1, p
            return
        assert p.returncode == 0, p.stderr
        outputs = [json.loads(line) for line in p.stdout.splitlines()]
        assert len(outputs)==len(rows)
        if full:
            return outputs
        return [item for row in outputs for item in row["actions"]]

def check(rows, expected):
    actions=run(rows)
    got=[x.get("text","-") for x in actions]
    assert got==expected,(got,expected)
    return actions

a,b,c,n,m,r="收到。","请确认位置。","正在返回。","早上好。","第一句","欢迎收听。"
if case=="feedback":
    rows=[e(visible_token=1),e(seq=0,visible_token=1),e(visible_token=1),
          e(story="visible",visible_token=1),e(),e(i=2),e(i=2,visible_token=1),
          e(i=2,visible_token=2),e(i=2,state="stopped",visible_token=2)]
    out=run(rows,full=True)
    assert [r["display"] for r in out]==["Submitted","Submitted","Visible","Idle",
        "Idle","Submitted","Submitted","Visible","Idle"]
    assert [r["ack_accepted"] for r in out]==[False,False,True,False,False,False,False,True,False]
    assert [a["token"] for r in out for a in r["actions"]]==[1,1,2,2]
    run([e(visible_token=-1)],bad=True)
elif case=="unsupported":
    out=run([e(),e(visible_token=1),e(state="stopped")],full=True,stub=True)
    assert [r["display"] for r in out]==["Unsupported","Unsupported","Idle"]
    assert all(r["adapter"]=="ps5-stub" and not r["actions"] and not r["ack_accepted"] for r in out)
elif case=="boundaries":
    check([e(ms=t) for t in [0,999,1000,2199,2200]]+[e("B",50),e("B",1200),e("X")],[a,"-",b,"-",c,"-"])
elif case=="overlap":
    run([e()],catalog+b"\ntest/A\tpolice\t999\t1200\t\tbad",True)
elif case=="invalid":
    for x in [b"\tpolice\t0\t1\t\tt", b"x\tpolice\t0\t1\t\t\xff",b"x\tpolice\t0\t1\t\t\xe0\x80\x80",
              b"x\tpolice\t-1\t1\t\tt",b"x\tpolice\t2\t2\t\tt",b"test/A\tnpc\t2500\t3000\t\tt",
              b"x\tpolice\t1\t2\t\tbad\ttab"]:
        run([e()],catalog+b"\n"+x,True)
elif case=="priority":
    check([e("M"),e("R",i=2),e("N",i=3),e("A",i=4),e("B",i=5),e(i=4,state="stopped")],
          [m,"-",r,"-",n,"-",a,"-",c])
elif case=="story":
    check([e(story="visible"),e(),e(ms=1100),e(ms=1200,story="visible"),e(ms=1300),
           e("N",i=2,story="visible"),e("N",i=2),e("B",i=3,story="unknown"),e("B",i=3)],[b,"-",c])
elif case=="stale":
    check([e(seq=3),e("B",seq=2),e("B",seq=3),e(session=2),e(session=1,state="stopped",seq=99)],[a,"-",a])
elif case=="pause":
    actions=check([e("M",200),e("M",400,state="paused"),e("M",400,state="paused"),e("M",400),e("M",1300)],
                  [m,"-",m,"-",m,"-","第二句"])
    assert actions[2]["paused"] and actions[4]["remaining_ms"]==600
elif case=="radio":
    check([e("M"),e("R"),e("X"),e("M",1900)], [m,"-",r,"-","第二句"])
    check([e("M"),e("R",i=2),e("M",state="stopped"),e("R",i=2,state="stopped")],[m,"-",r,"-"])
    check([e("M"),e("R"),e("M",state="stopped"),e("R",state="stopped")],[m,"-",r,"-"])
    check([e("M"),e("R",i=2),e("R",i=2,state="stopped")],[m,"-",r,"-"])
elif case=="reset":
    check([e(),dict(session=1,state="reset"),e("B",session=2),e(session=1,seq=300)],[a,"-",c])
elif case=="silence":
    check([e(audible="unknown"),e(),e(audible="no"),e("X")],[a,"-"])
elif case=="repeat":
    check([e()]*60+[e(state="stopped"),e(i=2),e(state="stopped")],[a,"-",a])
elif case=="gap":
    check([e("M",x) for x in [0,1000,1199,1200,2000]], [m,"-","第二句","-"])
elif case=="malformed":
    for x in [e(ms=-1),e(ms=0.25),e(seq=2**63),e(state="bad"),{},e(audible=True)]:
        run([x],bad=True)
else:
    raise ValueError(case)

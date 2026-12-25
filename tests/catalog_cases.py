"""Optional integration checks requiring the local Veyra database."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from resolve_key import resolve, DB

def check(expected, kind, **fields):
    r=resolve(DB,kind,**fields)
    actual=r.get("asset",r["status"])
    if actual!=expected:
        raise AssertionError((kind,fields,expected,r))
    print(kind,actual)

common=dict(bank="2ebc1000",stream="162e4d7a")
check("require_ordinal","police",**common)
check("audio_2ebc1000_162e4d7a_s01358","police",ordinal=1358,**common)
check("audio_2ebc1000_162e4d7a_s01359","police",ordinal=1359,**common)
check("unknown_or_ambiguous","police",ordinal=1360,**common)
check("audio_953f8000_0610020b","police",bank="108d3f000",stream="0610020b")
check("require_bank_and_stream","npc",stream="008ad557")
check("audio_306966000_008ad557","npc",bank="306966000",stream="008ad557",ordinal=46)
check("ordinal_mismatch","npc",bank="306966000",stream="008ad557",ordinal=47)
check("audio_1d154d000_00000000_18c39e4a","radio",bank="1d154d000",parent="00000000",stream="18c39e4a")
check("metadata_mismatch","radio",bank="1e81b1000",parent="00000000",stream="1c715303")
check("require_recording_hash","music",stream="0384536f")
check("019de834","music",recording="019de834")
check("unknown_or_ambiguous","music",recording="ffffffff")

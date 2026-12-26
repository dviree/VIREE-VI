"""Offline local 002 -> 003 matching. Never ship this profile with releases."""
import sys
import match_builds as mb

# Caminos resident/ingame_menu.c uses absolute 002 addresses (base 0x400000).
OLD = dict(GETPED=0x0707c1d0-0x400000, SETRANK=0x06ee5490-0x400000,
           SKILL=0x070c1f60-0x400000, SETSTAT=0x01a4aa80)
CONTROL = dict(SKILL=0x06bdcb10, SETSTAT=0x019d09a0)

def match(a, b):
    result = {}
    for name, old in OLD.items():
        votes = mb.moved(a,b,old,before=0,after=160)
        if not votes or votes[0][1] < 24 or (len(votes)>1 and votes[1][1]*3 >= votes[0][1]):
            raise ValueError(f'{name}: insufficient unique evidence')
        new = votes[0][0]
        if new != CONTROL.get(name,new) or new % 16 or new <= 0 or new+160 > len(b):
            raise ValueError(f'{name}: inconsistent mapping')
        if a[old:old+8] != b[new:new+8] or len(set(b[new:new+32])) < 8:
            raise ValueError(f'{name}: entry mismatch')
        result[name] = new
    if len(set(result.values())) != len(result):
        raise ValueError('aliased functions')
    return result

def profile(old,new):
    a,va = mb.text(old,True)
    b,vb = mb.text(new)
    if va or vb or a[0x4477f50:0x4477f55]!=bytes.fromhex('e94be8ffff') or b[0x1fab7de:0x1fab7e5]!=bytes.fromhex('4889f1c5d057ed'):
        raise ValueError('unexpected build or code base')
    syms=match(a,b)
    # Check that references to the original character table moved as expected.
    import struct
    hits=set()
    import re
    for m in re.finditer(rb'\x48\x8b[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]', b):
        p=m.start()
        if p+7>len(b) or p+7+struct.unpack_from('<i',b,p+3)[0]!=0xb09fc20:
            continue
        v=mb.moved(b,a,p,before=48,after=64)
        if v and v[0][1]>=12 and (len(v)==1 or v[0][1]>3*v[1][1]):
            q=v[0][0]
            if a[q:q+3]==b[p:p+3] and q+7+struct.unpack_from('<i',a,q+3)[0]==0xb143d30:
                hits.add(p)
    if len(hits)<2:
        raise ValueError('character table unconfirmed')
    return syms, {k:b[v:v+32] for k,v in syms.items()}

if __name__=='__main__':
    if len(sys.argv)!=3:
        sys.exit('usage: python3 tools/focus_profile.py old.bin new.bin')
    for key,value in profile(*sys.argv[1:])[0].items():
        print(key,hex(value))

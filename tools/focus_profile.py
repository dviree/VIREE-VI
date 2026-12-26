"""Offline local 002 -> 003 matching. Never ship this profile with releases."""
import sys
import match_builds as mb

# Caminos resident/ingame_menu.c uses absolute 002 addresses (base 0x400000).
OLD = dict(GETPED=0x0707c1d0-0x400000, SETRANK=0x06ee5490-0x400000,
           SKILL=0x070c1f60-0x400000, SETSTAT=0x01a4aa80)
CONTROL = dict(SKILL=0x06bdcb10, SETSTAT=0x019d09a0)

def ped_anchor(a, b, old, new):
    # Two mapped calls in the existing XML and b3.json, +43 and +203
    # from the proposed entry. Require identical entry through the first
    # call opcode, and both calls to agree on a single target per build.
    import struct
    if old != 0x06c7c1d0 or new != 0x06b98eb0:
        return False
    if a[old:old+44] != b[new:new+44]:
        return False
    for data, start in ((a, old), (b, new)):
        targets = []
        for offset in (43, 203):
            at = start + offset
            if data[at:at+1] != b'\xe8' or at+5 > len(data):
                return False
            targets.append(at+5+struct.unpack_from('<i', data, at+1)[0])
        if targets[0] != targets[1] or not 0 < targets[0] < len(data):
            return False
    return (b[new+43:new+48] == bytes.fromhex('e8608146f9') and
            b[new+203:new+208] == bytes.fromhex('e8c08046f9'))

def match(a, b, report=False):
    result, errors = {}, []
    for name, old in OLD.items():
        votes = mb.moved(a,b,old,before=0,after=160)
        unique = votes and votes[0][1] >= 24 and (len(votes)==1 or votes[1][1]*3 < votes[0][1])
        anchored = name == 'GETPED' and ped_anchor(a,b,old,0x06b98eb0)
        if report:
            print(name, 'candidates (RVA:votes)', ' '.join(f'{v:#x}:{n}' for v,n in votes) or 'none', flush=True)
            if name == 'GETPED':
                print('GETPED anchors', anchored, 'entry bytes equal:',
                      sum(x==y for x,y in zip(a[old:old+44], b[0x06b98eb0:0x06b98eb0+44])), '/44')
        if not unique and not anchored:
            errors.append(name + ': insufficient unique evidence')
            continue
        new = votes[0][0] if unique else 0x06b98eb0
        if (name == 'GETPED' and new != 0x06b98eb0) or new != CONTROL.get(name,new) or new % 16 or new <= 0 or new+160 > len(b):
            errors.append(name + ': inconsistent mapping')
        elif a[old:old+8] != b[new:new+8] or len(set(b[new:new+32])) < 8:
            errors.append(name + ': entry mismatch')
        else:
            result[name] = new
    if len(set(result.values())) != len(result):
        errors.append('aliased functions')
    if errors:
        raise ValueError(', '.join(errors))
    return result

def profile(old,new,report=False):
    a,va = mb.text(old,True)
    b,vb = mb.text(new)
    if va or vb or a[0x4477f50:0x4477f55]!=bytes.fromhex('e94be8ffff') or b[0x1fab7de:0x1fab7e5]!=bytes.fromhex('4889f1c5d057ed'):
        raise ValueError('unexpected build or code base')
    try:
        syms=match(a,b,report)
    except ValueError as ex:
        if not report:
            raise
        syms=None
        reason=str(ex)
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
    if report:
        print('CHARTAB confirmed references:',len(hits),flush=True)
        if syms is None:
            raise ValueError(reason)
    if len(hits)<2:
        raise ValueError('character table unconfirmed')
    return syms, {k:b[v:v+32] for k,v in syms.items()}

if __name__=='__main__':
    if len(sys.argv)!=3:
        sys.exit('usage: python3 tools/focus_profile.py old.bin new.bin')
    try:
        matched = profile(*sys.argv[1:], report=True)[0]
    except ValueError as exc:
        sys.exit(f'STOP: {exc}')
    for key,value in matched.items():
        print(key,hex(value))

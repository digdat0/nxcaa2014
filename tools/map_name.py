"""Name host offsets with a link map (the Switch ELF is stripped).

Usage: python tools/map_name.py app/out/switch-pgo-use/renut.map <file with +0xOFFSET>
Each +0x<offset> (offset from the module base, as stall dumps print them) becomes [symbol+0xdelta].
For a raw host address, subtract the dump's module base first.
"""
import re,sys,bisect
syms=[]
for l in open(sys.argv[1],errors='ignore'):
    m=re.match(r'^\s+0x([0-9a-f]{16})\s+(\S.*)$',l)
    if m and not m.group(2).startswith(('0x','.','PROVIDE','ASSERT')) and '=' not in m.group(2):
        syms.append((int(m.group(1),16),m.group(2).strip()))
syms.sort(); addrs=[a for a,_ in syms]
def name(o):
    i=bisect.bisect_right(addrs,o)-1
    return f"{syms[i][1][:60]}+{o-syms[i][0]:#x}" if i>=0 else '?'
for l in open(sys.argv[2],errors='ignore'):
    print(re.sub(r'\+0x([0-9a-f]+)',lambda m:f"[{name(int(m.group(1),16))}]",l.rstrip()))

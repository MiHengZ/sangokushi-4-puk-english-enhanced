"""Unpacked EXE -> dumps/exe_strings.tsv. use: extract_exe.py unpacked.exe disasm.txt out.tsv
kind: code = pushed/moved by code (refs = instruction addresses); table = in a pointer table (refs = slots);
      inline = no direct reference: part of a fixed-size array, must be translated through its accessor."""
import sys, re, struct, bisect
exe, asm, out = sys.argv[1:4]
d = open(exe, 'rb').read(); B = 0x400000; LO, HI = 0xd6000, 0xf3000
def text(t):
    try: u = t.decode('cp932')
    except UnicodeDecodeError: return None
    ok = re.search('[\u3041-\u30ff\u4e00-\u9fff々]|[\uff66-\uff9f]{2}|[\uff01-\uff5e]', u) and all((ord(c) >= 32 or c in '\n\t\x1b') and not '\ue000' <= c <= '\uf8ff' for c in u)
    return u if ok and len(t) > 1 else None
T = {}
for l in open(asm, errors='replace'):
    m = re.match(r'\s*([0-9a-f]+):\s*(.*)', l)
    if m:
        for h in re.findall(r'0x(4[d-f][0-9a-f]{4})\b', m[2]): T.setdefault(int(h, 16), ([], []))[0].append(int(m[1], 16))
for o in range(LO, HI, 4):
    v = struct.unpack('<I', d[o:o+4])[0]
    if LO+B <= v < HI+B: T.setdefault(v, ([], []))[1].append(o+B)
S = {}; imm = {}; tab = {}; inside = set()
for v, (c, t) in T.items():
    if not LO+B <= v < HI+B: continue
    e = d.index(b'\0', v-B); u = text(d[v-B:e])
    if u: S[v] = u; inside.add(e); (c and imm.update({v: c})); (t and tab.update({v: t}))
p = LO
for t in d[LO:HI].split(b'\0'):
    a = p; p += len(t)+1
    if a+len(t) in inside: continue
    u = text(t)
    if u: S[a+B] = u
n = {'code': 0, 'table': 0, 'inline': 0}
with open(out, 'w', encoding='utf-8', newline='\n') as f:
    f.write('va\tkind\tbytes\tfragment\trefs\tjapanese\n')
    for a in sorted(S):
        k = 'code' if a in imm else 'table' if a in tab else 'inline'
        if k == 'inline' and a < 0x4dc000: continue
        n[k] += 1; u = S[a]; r = imm.get(a, []) + tab.get(a, [])
        fr = 'y' if re.search('[\u3041-\u3096\u4e00-\u9fff]%s$|%s(\n|$)', u) and '%s' in u else ''
        f.write(f"{a:06X}\t{k}\t{len(u.encode('cp932'))}\t{fr}\t{' '.join('%06X' % x for x in r)}\t" + u.replace('\n', '\\n').replace('\x1b', '{ESC}').replace('\t', '\\t') + '\n')
print(n)

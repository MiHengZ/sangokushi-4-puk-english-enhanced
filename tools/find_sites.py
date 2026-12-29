"""exact 4-byte slots that hold each string's address -> dumps/string_sites.json. use: find_sites.py unpacked.exe disasm.txt"""
import sys, os, json, struct, re
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); d = open(sys.argv[1], 'rb').read(); B = 0x400000; out = {}
A = sorted(int(m[1], 16) for m in (re.match(r'\s*([0-9a-f]+):', l) for l in open(sys.argv[2], errors='replace')) if m)
nx = dict(zip(A, A[1:]))
for l in open(f'{R}/dumps/exe_strings.tsv', encoding='utf-8').read().split('\n')[1:-1]:
    va, k, _, _, refs, _ = l.split('\t'); v = struct.pack('<I', int(va, 16)); s = []
    for r in refs.split():
        r = int(r, 16)
        if r >= 0x4d6000: s.append(r); continue
        i = d.find(v, r-B, r-B+12)
        if i >= 0: s.append(i+B)
        else: print("no slot", va, hex(r))
    if s: out[va] = s
json.dump(out, open(f'{R}/dumps/string_sites.json', 'w')); print(len(out))

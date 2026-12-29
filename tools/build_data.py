"""tr/*.tsv -> San4_EN.dat.  use: build_data.py OUT_FILE
tr/strings_en.tsv: va <tab> english   tr/messages_en.tsv: id <tab> english script   tr/officer_names.tsv, tr/place_names.tsv"""
import sys, os, struct
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, ROOT+'/tools')
from s4lib import *
from gaiji import MAP
rd = lambda f: [l.split('\t') for l in open(f'{ROOT}/{f}', encoding='utf-8').read().split('\n') if l and not l.startswith('#')]
REV = {v: k for k, v in MAP.items()}
jpb = lambda s: b''.join(struct.pack('>H', REV[c]) if c in REV else c.encode('cp932') for c in s)
src = {r[0]: r for r in rd('dumps/exe_strings.tsv')[1:]}; sites = __import__('json').load(open(f'{ROOT}/dumps/string_sites.json'))
N = {}
for r in rd('tr/officer_names.tsv')[1:]: N[bytes.fromhex(r[2])] = (r[3]+' '+r[4]).strip()
for r in rd('tr/place_names.tsv'):
    if r[0] in ('City', 'Tribe', 'Item'): N.setdefault(jpb(r[1]), r[2])
def short(m):                       # {N:text}: 2-byte code for a text that must fit a tiny field
    k = b'\x01'+m[1].encode(); N.setdefault(k, m[1]); i = list(N).index(k); t = i % 188 + 0x40
    return bytes([0xf0+i//188, t+1 if t >= 0x7f else t]).decode('latin-1')
out = b'S4EN'; S = b''; n = 0
T = rd('tr/strings_en.tsv'); done = {r[0] for r in T}; same = {r[0][1:]: r[1] for r in T if r[0][0] == '='}   # =Japanese: every string with this text
T = [r for r in T if r[0][0] != '='] + [[va, same[r[5]]] for va, r in src.items() if r[5] in same and va not in done and va in sites]
for va, en in T:
    jp = src[va][5]; assert va in sites, va
    if (jp.count('%') != en.count('%') and va != '4EDA7C' if '$' not in en and en.count('%') else en.count('%') > jp.count('%') or any(int(x) > jp.count('%') for x in re.findall(r'%(\d)\$', en))): raise SystemExit(f'{va}: % count differs: {jp} / {en}')
    K = lambda t: [{'d': 'n', 'u': 'n', 'l': 'n'}.get(x[-1], x[-1]) for x in re.findall(r'%-?\d*l?[a-zL]', t)]     # kinds of the pieces must agree
    if '$' in en: assert all(K(jp)[int(i)-1] == ('s' if c == 'L' else 'n' if c in 'du' else c) for i, c in re.findall(r'%(\d)\$(\w)', en)) and len(re.findall(r'%\d\$', en)) == en.count('%'), (va, jp, en)
    else: assert K(jp)[:len(K(en))] == K(en), (va, jp, en)
    en = re.sub(r'\{T(\d+)\}', lambda m: '\x0f'+chr(32+int(m[1])), en)   # {T9}: continue at column 9
    t = en.replace('\\n', '\n').replace('{ESC}', '\x1b').replace('{_}', '\x7f').replace('{M}', '\x0e').encode('ascii'); t = re.sub(r'\{N:([^}]*)\}', short, t.decode()).encode('latin-1') + b'\0'
    S += struct.pack('<II', int(va, 16), len(sites[va])) + b''.join(struct.pack('<I', a) for a in sites[va]) + struct.pack('<H', len(t)) + t; n += 1
out += struct.pack('<I', n) + S; M = b''; m = 0
for i, en in rd('tr/messages_en.tsv'):
    if 6020 <= int(i.lstrip('P')) <= 6028: assert len(en) <= 47 and en[8:11] == '   ', en   # fixed 50-byte slots, date = 11 characters
    b = msg_bytes(en if en.endswith('{end}') else en+'{end}'); k = 100000+int(i[1:]) if i[0] == 'P' else int(i)
    M += struct.pack('<IH', k, len(b)) + b; m += 1
out += struct.pack('<I', m) + M
out += struct.pack('<I', len(N)) + b''.join(k+b'\0'+v.encode('ascii')+b'\0' for k, v in N.items())
F = open(ROOT+'/tr/map_fill.bin', 'rb').read(); out += struct.pack('<I', len(F)) + F     # ground for the city names on the map, see tools/map_fill.py
F = open(ROOT+'/tr/icons.bin', 'rb').read(); out += struct.pack('<I', len(F)) + F        # captions of the buttons, see tools/make_icons.py
open(sys.argv[1], 'wb').write(out); print(f'{n} strings, {m} messages, {len(N)} names, {len(out)} bytes')

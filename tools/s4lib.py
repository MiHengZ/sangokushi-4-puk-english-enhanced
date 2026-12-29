"""三國志IV PUK file formats: LS11 archives, NPK016 pictures, planar icons, message scripts."""
import struct, re
from gaiji import MAP as GAIJI   # custom characters; written back by tools when building

# ---------- LS11 (Koei archive) ----------
def ls11_unpack(b):
    assert b[:4] == b'LS11'
    dic, p, out = b[16:272], 272, []
    while True:
        c, u, o = struct.unpack('>III', b[p:p+12])
        if c == 0: break
        p += 12
        st = ''.join(f'{x:08b}' for x in b[o:o+c]); pos = 0; r = bytearray()
        def code():
            nonlocal pos
            e = st.index('0', pos); k = e - pos + 1; pos = e + 1
            v = int(st[pos:pos+k], 2); pos += k
            return (1 << k) - 2 + v
        while len(r) < u:
            v = code()
            if v < 256: r.append(dic[v])
            else:
                d = v - 256; n = code() + 3
                for _ in range(n): r.append(r[-d])
        assert len(r) == u
        out.append(bytes(r))
    return out

def _enc(v):
    k = 1
    while v >= (1 << (k+1)) - 2: k += 1
    return '1'*(k-1) + '0' + format(v - ((1 << k) - 2), f'0{k}b')

def ls11_pack(blocks, window=8000):
    from collections import Counter
    cnt = Counter(b''.join(blocks)); dic = bytes(sorted(range(256), key=lambda c: (-cnt[c], c)))
    inv = {c: i for i, c in enumerate(dic)}; lit = [_enc(inv[c]) for c in range(256)]
    comp = []
    for d in blocks:
        out, i, heads = [], 0, {}
        while i < len(d):
            best = (0, 0)
            for j in reversed(heads.get(d[i:i+3], ())[-60:] if len(d)-i >= 3 else ()):
                if i-j > window: break
                n = 3
                while i+n < len(d) and n < 300 and d[j+n] == d[i+n]: n += 1
                gain = sum(len(lit[c]) for c in d[i:i+n]) - len(_enc(256+i-j)) - len(_enc(n-3))
                if gain > best[0]: best = (gain, n, i-j)
            n = best[1] if best[0] > 0 else 1
            out.append(_enc(256+best[2]) + _enc(n-3) if best[0] > 0 else lit[d[i]])
            for k in range(i, i+n): heads.setdefault(d[k:k+3], []).append(k)
            i += n
        s = ''.join(out); s += '0' * (-len(s) % 8)
        comp.append(int(s, 2).to_bytes(len(s)//8, 'big'))
    off = 272 + 12*len(blocks) + 4; tab = b''; body = b''
    for c, d in zip(comp, blocks): tab += struct.pack('>III', len(c), len(d), off+len(body)); body += c
    return b'LS11' + bytes(12) + dic + tab + bytes(4) + body

# ---------- message blocks ----------
# block = u16 offsets, then scripts. Script codes (engine: 0x48BB62):
#   01 'I' cond ... 05 05 05   if;  01 'S' expr  switch;  01 'J' id  jump;  01 'C' id  call
#   02 xx yy  value/name;  1B 'C'n colour;  1B 'W'n;  1B K/H katakana/hiragana for A6-DF bytes
#   05 05 05  end of branch
def msg_split(blk):
    n = struct.unpack('<H', blk[:2])[0]//2
    o = list(struct.unpack(f'<{n}H', blk[:2*n])) + [len(blk)]
    return [blk[o[i]:o[i+1]] for i in range(n)]

def msg_join(ent):
    p = 2*len(ent); t = b''
    for e in ent: t += struct.pack('<H', p); p += len(e)
    assert p < 65536
    return t + b''.join(ent)

HALF = {}
_k = 'をぁぃぅぇぉゃゅょっーあいうえおかきくけこさしすせそたちつてとなにぬねのはひふへほまみむめもやゆよらりるれろわん'
for i, c in enumerate(_k): HALF[0xa6+i] = c
_dak = dict(zip('うかきくけこさしすせそたちつてとはひふへほ', 'ゔがぎぐげござじずぜぞだぢづでどばびぶべぼ')); _han = dict(zip('はひふへほ', 'ぱぴぷぺぽ'))
def _kana(c, kata): return chr(ord(c)+0x60) if kata and 'ぁ' <= c <= 'ゔ' else c

class R:
    def __init__(s, b): s.b, s.p = b, 0
    def g(s): v = s.b[s.p]; s.p += 1; return v

VAR2 = {0x14, 0x15}; VARPP = {0x16, 0x17, 0x18, 0x19, 0x1c, 0x1d, 0x1e}
def _digits(r, first=b''):
    s = first
    while r.p < len(r.b) and 48 <= r.b[r.p] <= 57 and len(s) < 5: s += bytes([r.g()])
    return s.decode()
def _person(r): a = r.g(); return f'{a:02x}{r.g():02x}'
def _term(r):
    a = r.g()
    if a != 2: return _digits(r, bytes([a]))
    a = r.g()
    if a < 0x0e:
        c = r.g()
        return f'${a:x}.30.{r.g():02x}' if a < 0x0b and c == 0x30 else f'${a:x}.{c:02x}'   # .30.xx = value of that officer's city
    if a == 100: return f'${a:x}.{r.g():02x}'
    if a in VAR2: return f'${a:x}#{_digits(r)}'
    if a in VARPP: return f'${a:x}({_person(r)},{_person(r)})'
    if a == 0x1b: return f'${a:x}({_person(r)})'
    return f'${a:x}'
def _expr(r):
    s = _term(r)
    while r.b[r.p] == 3: r.g(); s += chr(r.g()); s += _term(r)
    return s
def _cond(r):
    def one():
        s = _expr(r)
        if r.b[r.p] == 4: r.g(); s += {0x21:'!=',0x3c:'<',0x3d:'==',0x3e:'>',0x7b:'<=',0x7d:'>='}[r.g()]; s += _expr(r)
        return s
    s = one()
    while r.b[r.p] == 6: r.g(); s += ' '+chr(r.g())+' '; s += one()
    return s

def msg_text(e):
    """script bytes -> readable text. {if ..} {end} {$1.64} {C4} ... newline = \\n"""
    r = R(e); s = ''; kata = False
    while r.p < len(e):
        c = r.g()
        if c >= 0x20:
            if 0x81 <= c <= 0x9f or c >= 0xe0:
                w = bytes([c, r.g()])
                try: s += w.decode('cp932') if not (0xeb <= c <= 0xec) else GAIJI[c*256+w[1]]
                except UnicodeDecodeError: s += f'{{G{w.hex()}}}'
            elif 0xa6 <= c <= 0xdf and c < 0xde:
                k = HALF[c]
                if r.p < len(e) and e[r.p] == 0xde: r.g(); k = _dak.get(k, k+'゛')
                elif r.p < len(e) and e[r.p] == 0xdf: r.g(); k = _han.get(k, k+'゜')
                s += _kana(k, kata)
            else: s += chr(c) if c < 0x7f else f'{{x{c:02x}}}'
            continue
        # any control code resets katakana mode (0x48BDB9)
        kata = False
        if c == 10: s += '\\n'
        elif c == 5:
            if e[r.p:r.p+2] == b'\5\5': r.p += 2; s += '{end}'
            else: s += '{x05}'
        elif c == 1:
            k = chr(r.g())
            if k == 'I': s += '{if '+_cond(r)+'}'
            elif k == 'S': s += '{switch '+_expr(r)+'}'
            elif k in 'JC': s += '{%s %d}' % ({'J':'jump','C':'call'}[k], r.g()+256*r.g())
            else: raise ValueError(k)
        elif c == 2: r.p -= 1; s += '{'+_expr(r)+'}'
        elif c == 0x1b:
            k = chr(r.g())
            if k == 'K': kata = True; s += '{K}'
            elif k == 'H': s += '{H}'
            else: s += '{'+k+chr(r.g())+'}'
        else: s += f'{{x{c:02x}}}'
    return s

_REV = {v: k for k, v in GAIJI.items()}
def _enc_expr(s):
    """inverse of _expr/_cond (one expression string)"""
    o = b''; i = 0
    while i < len(s):
        m = re.compile(r'\$([0-9a-f]+)(?:\.30\.([0-9a-f]{2})|\.([0-9a-f]{2})|#(\d+)|\(([0-9a-f]{4})(?:,([0-9a-f]{4}))?\))?').match(s, i)
        if m:
            o += bytes([2, int(m[1], 16)])
            if m[2]: o += b'\x30' + bytes.fromhex(m[2])
            elif m[3]: o += bytes.fromhex(m[3])
            elif m[4]: o += m[4].encode()
            elif m[5]: o += bytes.fromhex(m[5] + (m[6] or ''))
            i = m.end(); continue
        for t, b in (('!=', b'\4!'), ('<=', b'\4{'), ('>=', b'\4}'), ('==', b'\4='), ('<', b'\4<'), ('>', b'\4>'), (' & ', b'\6&'), (' | ', b'\6|')):
            if s.startswith(t, i): o += b; i += len(t); break
        else:
            if s[i].isdigit(): o += s[i].encode(); i += 1
            elif s[i] in '+-*/%': o += b'\3' + s[i].encode(); i += 1
            else: raise ValueError(s[i:])
    return o
def msg_bytes(t):
    """readable text -> script bytes (plain ASCII and kanji; kana written full width as they are not needed in English)"""
    o = b''
    for p in re.split(r'(\{[^{}]*\})', t.replace('{100', '{100')):
        if p.startswith('{') and p.endswith('}'):
            q = p[1:-1]
            if q == 'end': o += b'\5\5\5'
            elif q.startswith('if '): o += b'\1I' + _enc_expr(q[3:])
            elif q.startswith('switch '): o += b'\1S' + _enc_expr(q[7:])
            elif q.startswith('jump '): o += b'\1J' + struct.pack('<H', int(q[5:]))
            elif q.startswith('call '): o += b'\1C' + struct.pack('<H', int(q[5:]))
            elif q.startswith('$'): o += _enc_expr(q)
            elif re.fullmatch('[CW].', q): o += b'\x1b' + q.encode()
            else: raise ValueError(p)
        else: o += b''.join(struct.pack('>H', _REV[c]) if c in _REV else c.encode('cp932') for c in p.replace('\\n', '\n'))
    return o

# ---------- NPK016 pictures ----------
def npk_find(b): return [m.start() for m in re.finditer(b'NPK0?1', b)]
def npk_decode(b, p=0):
    import numpy as np
    w, h = struct.unpack('<2H', b[p+12:p+16]); pal = struct.unpack('<16H', b[p+16:p+48])
    d = b[p+48:]; n = (w+3)//4; W = n*4; o = bytearray(); q = f = 0
    for y in range(h):
        x = 0
        while x < n:
            if not f & 0xff00: f = 0xff00 | d[q]; q += 1
            if f & 1:
                a = d[q]; q += 1; l = (a & 31)+1; k = ((a >> 5) & 3)*4+4
                if a & 128: k *= W//4
                for _ in range(l*4): o.append(o[-k])
                x += l
            else:
                a, c = d[q], d[q+1]; q += 2
                for _ in range(4):
                    o.append(((c >> 3) & 1) | ((c >> 6) & 2) | ((a >> 1) & 4) | ((a >> 4) & 8))
                    a = a*2 & 255; c = c*2 & 255
                x += 1
            f >>= 1
    rgb = [((v >> 4 & 15)*17, (v >> 8 & 15)*17, (v & 15)*17) for v in pal]   # 0GRB
    return np.frombuffer(bytes(o), np.uint8).reshape(h, W)[:, :w], rgb, 48+q

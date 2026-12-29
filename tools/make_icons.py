"""tr/icons.tsv + font/small.txt -> tr/icons.bin, preview.  use: make_icons.py GAME_DIR [preview.png]
Entries: file (0 GRAPH, 1 HEGRP, 2 HWGRP, 3 investment panel: offset = (y*272+x)/2, colours of the window), offset, width/8, height, planes, then one operation per pixel:
0-15 = colour (bit n = plane n), 254 = keep, 253 dx dy = colour of another pixel of the same picture (Koei's picture is not contained)."""
import sys, os, struct
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, ROOT+'/tools')
from s4lib import *
import numpy as np
game = sys.argv[1]; F = {}
for l in open(ROOT+'/font/small.txt'):
    l = l.rstrip('\n')
    if not l or l[0] == '#': continue
    k, r = l.split('\t'); r = r.split('/'); w = max(map(len, r)); F[k] = np.array([[c == '#' for c in (r[i] if i < len(r) else '').ljust(w, '.')] for i in range(10)])
def word(t, room):                          # narrower letters where the word needs them
    v = [''.join(c) for c in t]
    def width(): return sum(2 if c == ' ' else F[c].shape[1] for c in v)+len(v)-1
    for c in ['r', 'c']+[chr(x) for x in range(65, 91)]:
        for i, x in enumerate(v):
            if width() > room and x == c and c+':n' in F: v[i] = c+':n'
    if width() > room: raise SystemExit(f'{t}: {width()} pixels, room for {room}')
    o = np.zeros((10, width()), bool); x = 0
    for c in v:
        if c == ' ': x += 3; continue
        o[:, x:x+F[c].shape[1]] = F[c]; x += F[c].shape[1]+1
    return o
def get(b, o, w, h, p):
    a = np.frombuffer(b[o:o+w//8*p*h], np.uint8).reshape(h, w//8, p); return (np.unpackbits(a[..., None], axis=-1).astype(int)*(1 << np.arange(p))[None, None, :, None]).sum(2).reshape(h, w)
G = ls11_unpack(open(game+'/GRAPH.S4', 'rb').read())[0]; E = open(game+'/HEGRP.S4', 'rb').read(); H = open(game+'/HWGRP.S4', 'rb').read()
STAT = []; SRC = {0: G, 1: E, 2: H}; out = b''; n = 0; prev = []
def outline(m):
    o = m.copy(); q = np.pad(m, 1)
    for dy in (0, 1, 2):
        for dx in (0, 1, 2): o |= q[dy:dy+m.shape[0], dx:dx+m.shape[1]]
    return o
def fill(pic, bad):                         # offsets for the painted-over pixels, nearest look-alike surroundings
    pic = pic.copy(); known = ~bad; off = {}; h, w = pic.shape
    while (~known).any():
        best = None
        for y, x in zip(*np.where(~known)):
            k = sum(known[v, u] for v in range(max(y-1, 0), min(y+2, h)) for u in range(max(x-1, 0), min(x+2, w)))
            if best is None or k > best[0]: best = (k, y, x)
        _, y, x = best; bd = None
        for q in range(h):
            for p in range(w):
                if bad[q, p]: continue
                d = abs(q-y)*.35+abs(p-x)*.12
                for v in (-2, -1, 0, 1, 2):
                    for u in (-2, -1, 0, 1, 2):
                        if (u or v) and 0 <= y+v < h and 0 <= x+u < w and known[y+v, x+u]:
                            d += 1.2 if not (0 <= q+v < h and 0 <= p+u < w) or bad[q+v, p+u] else float(pic[q+v, p+u] != pic[y+v, x+u])
                if bd is None or d < bd[0]: bd = (d, q, p)
        off[y, x] = (bd[2]-x, bd[1]-y); pic[y, x] = pic[bd[1], bd[2]]; known[y, x] = True
    return off, pic
for l in open(ROOT+'/tr/icons.tsv', encoding='utf-8'):
    if l[0] == '#': continue
    kind, i, jp, en = l.rstrip('\n').split('\t'); i = int(i); jobs = []
    if kind == 'stat':                        # labels beside the bars on the map: 16 wide, a bitmap for the add-on
        t = word(en, 16); m = np.zeros((10, 16), bool); m[:, :t.shape[1]] = t; STAT.append((en, [int(''.join('01'[int(v)] for v in q), 2) for q in m]))
        continue
    if kind == 'main':
        ops = np.full((32, 32), 254); ops[18:] = 0; m = word(en, 32); x = (32-m.shape[1])//2
        for r in range(10): ops[20+r, x:x+m.shape[1]][m[r]] = 6 if r in (7, 8, 9) else 7      # planes: 1 red, 2 green ...
        jobs = [(0, i*0x180, 32, 32, 3, ops, {})]
    elif kind in ('cap', 'battle'):
        ops = np.zeros((16, 32), int); m = word(en, 32); x = (32-m.shape[1])//2
        for r in range(10): ops[4+r, x:x+m.shape[1]][m[r]] = 2 if r in (7, 8, 9) else 3
        jobs = [(0, 0x2e74+i*0x80, 32, 16, 2, ops, {}) if kind == 'cap' else (1, 0x300+i*0x80, 32, 16, 2, ops, {})]
    elif kind == 'small':
        ops = np.zeros((16, 16), int); m = np.zeros((16, 16), bool); t = word(en, 16); x = (16-t.shape[1])//2; m[4:14, x:x+t.shape[1]] = t
        ops[outline(m)] = 8; ops[m] = 15; ops[11:][m[11:]] = 14; jobs = [(0, 0x4c74+i*0x80, 16, 16, 4, ops, {})]
    elif kind == 'button':                    # painted OK, Cancel, Funds: one flat face, same lettering
        o, w, h, x0, y0, x1, y1, c = ((0x1c80, 40, 24, 7, 7, 35, 19, 4), (0x1de8, 48, 24, 9, 7, 39, 20, 2), (0x1f98, 56, 20, 5, 4, 50, 18, 2))[i]
        ops = np.full((h, w), 254); ops[y0:y1, x0:x1] = c; m = word(en, x1-x0); x = x0+(x1-x0-m.shape[1])//2; y = y0+(y1-y0-9)//2
        z = np.zeros((h, w), bool); z[y:y+10, x:x+m.shape[1]] = m; q = np.zeros_like(z); q[1:, 1:] = z[:-1, :-1]; ops[q & (ops != 254)] = 6; ops[z] = 0; jobs = [(0, o, w, h, 3, ops, {})]
        for px, py in (((176, 12),), ((216, 12),), tuple((156, 86+76*k) for k in range(4)))[i]:        # the same buttons painted into the investment panel
            q0, r0, q1, r1 = ((6, 5, 35, 18), (7, 5, 38, 18), (6, 3, 50, 17))[i]; u = np.full((h, w), 254); u[r0:r1, q0:q1] = 1; z = np.zeros((h, w), bool); x = q0+(q1-q0-m.shape[1])//2; y = r0+(r1-r0-9)//2; z[y:y+10, x:x+m.shape[1]] = m
            sh = np.zeros_like(z); sh[1:, 1:] = z[:-1, :-1]; u[sh & (u == 1)] = 6; u[z] = 0
            yy, xx = np.mgrid[py:py+h, px:px+w]; t = np.full((h, w), 254); t[u != 254] = np.where((xx+yy) % 2, 12, 14)[u != 254] if i == 0 else 11; t[u == 6] = 15; t[u == 0] = 8; jobs.append((3, (py*272+px)//2, w, h, 4, t, {}))
    elif kind == 'panel':                     # investment panel, drawn over the finished window: 0-3 squares, 4-7 fields
        x0, y0, w, h, a, b = (18, 52+76*i, 32, 24, 10, 13) if i < 4 else (160, 52+76*(i-4), 64, 16, 14, 13)
        yy, xx = np.mgrid[y0:y0+h, x0:x0+w]; ops = np.where((xx+yy) % 2 == 0, a, b); m = word(en, w-2); z = np.zeros((h, w), bool); x = (w-m.shape[1])//2; y = (h-m.shape[0]+1)//2; z[y:y+m.shape[0], x:x+m.shape[1]] = m
        ops[outline(z)] = 15 if i < 4 else 14; ops[z] = 10; jobs = [(3, (y0*272+x0)//2, w, h, 4, ops, {})]
    else:
        for f, o, p in ((0, 0x2574+i*0x180, 3), (2, 0x3600+i*0x200, 4)):
            pic = get(SRC[f], o, 32, 32, p); m = np.zeros((32, 32), bool); t = word(en, 30); m[21:31, 2:2+t.shape[1]] = t
            ref = get(SRC[0], 0x2574+i*0x180, 32, 32, 3); bad = np.zeros((32, 32), bool); bad[16:, :18] = True
            if f == 0: prev.append(pic)
            jobs.append((f, o, 32, 32, p, m, bad))
    for f, o, w, h, p, ops, off in jobs:
        if kind == 'season':
            pic = get(SRC[f], o, w, h, p); m, bad = ops, off
            s3 = get(SRC[0], 0x2574+i*0x180, 32, 32, 3); black = np.zeros((32, 32), bool); black[17:, :18] = s3[17:, :18] == 0; comp = np.zeros_like(black); comp[24, :18] = black[24, :18]   # the painted sign: black rim, gold and white strokes
            for _ in range(60):
                q = np.pad(comp, 1); comp = black & (q[:-2, 1:-1] | q[2:, 1:-1] | q[1:-1, :-2] | q[1:-1, 2:] | q[:-2, :-2] | q[2:, 2:] | q[:-2, 2:] | q[2:, :-2] | comp)
            q = np.pad(comp, 1); near = q[:-2, 1:-1] | q[2:, 1:-1] | q[1:-1, :-2] | q[1:-1, 2:]; bad = np.zeros((32, 32), bool); bad[16:, :19] = (comp | (near & np.isin(s3, (6, 7, 4))))[16:, :19]
            off, _ = fill(pic, bad); ops = np.full((h, w), 254); white = (1 << p)-1 if p == 3 else 15; ops[outline(m)] = 0 if p == 3 else 8; ops[m] = white
            for k in list(off):
                if ops[k] != 254: del off[k]
        b = b''
        for y in range(h):
            for x in range(w): b += struct.pack('Bbb', 253, *off[y, x]) if (y, x) in off else bytes([ops[y, x]])
        out += struct.pack('<BHBBBH', f, o, w//8, h, p, len(b))+b; n += 1
open(ROOT+'/src/stats.h', 'w').write('/* made by tools/make_icons.py: labels of the bars on the map */\nstatic const WORD g_stat_px[%d][10] = {\n' % len(STAT)+''.join('{%s}, /* %s */\n' % (','.join('0x%04x' % v for v in q), e) for e, q in STAT)+'};\n')
open(ROOT+'/tr/icons.bin', 'wb').write(struct.pack('<H', n)+out); print(n, 'pictures,', len(out), 'bytes')
if len(sys.argv) > 2:
    from PIL import Image
    P3 = np.array([(8,16,16),(60,60,160),(40,120,40),(90,170,200),(200,60,40),(200,150,60),(230,200,90),(240,240,230)], np.uint8)
    q = 2; T = []
    for _ in range(n):
        f, o, w, h, p, L = struct.unpack('<BHBBBH', (struct.pack('<H', n)+out)[q:q+8]); b = (struct.pack('<H', n)+out)[q+8:q+8+L]; q += 8+L; w *= 8
        if f == 3 or w > 32: continue
        pic = get(SRC[f], o, w, h, p); new = pic.copy(); k = 0
        for y in range(h):
            for x in range(w):
                if b[k] == 253: dx, dy = struct.unpack('bb', b[k+1:k+3]); new[y, x] = pic[y+dy, x+dx]; k += 3; continue
                if b[k] != 254: new[y, x] = b[k]
                k += 1
        if p == 3: c = P3[(new & 1)*4+(new & 2)+(new >> 2)]
        elif p == 2: c = P3[np.array([0, 1, 6, 7])[new]]
        else: c = P3[np.where(new == 8, 0, np.where(new == 15, 7, np.where(new == 14, 6, new & 7)))]
        t = np.zeros((36, 36, 3), np.uint8)+90; t[2:2+h, 2:2+w] = c; T.append(t)
    T += [np.zeros((36, 36, 3), np.uint8)]*(-len(T) % 16); im = np.vstack([np.hstack(T[i:i+16]) for i in range(0, len(T), 16)]); Image.fromarray(im).resize((im.shape[1]*3, im.shape[0]*3), 0).save(sys.argv[2])

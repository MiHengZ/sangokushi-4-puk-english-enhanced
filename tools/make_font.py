"""font/letters.txt -> src/font.h : 16-row glyphs up to 16 pixels wide. Digits keep the game's 8-pixel cell so columns line up."""
import os, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
L = open(f'{R}/font/letters.txt').read().split('\n'); G = {}; i = 0
while i < len(L):
    if len(L[i]) >= 3 and L[i][1] == ' ' and L[i][2:].isdigit():
        c, top = L[i][0], int(L[i][2:]); rows = []; i += 1
        while i < len(L) and L[i] and set(L[i]) <= set('.#') and not (len(L[i]) >= 3 and L[i][1] == ' '): rows.append(L[i]); i += 1
        assert len({len(r) for r in rows}) == 1, (c, rows); assert top+len(rows) <= 16, c
        G[c] = (top, rows)
    else: i += 1
def glyph(c):
    if c == ' ': return 5, [0]*16
    top, rows = G[c]; w = len(rows[0]); lead = 0; adv = w+1
    if c.isdigit(): lead, adv = 1, 8
    v = [0]*16
    for y, r in enumerate(rows): v[top+y] = sum(1 << (15-lead-x) for x, p in enumerate(r) if p == '#')
    return adv, v
if __name__ == '__main__':
    miss = [chr(c) for c in range(33, 127) if chr(c) not in G]; print('glyphs', len(G), 'missing', miss)
    os.makedirs(f'{R}/src', exist_ok=True)
    with open(f'{R}/src/font.h', 'w', newline='\n') as f:
        f.write('/* made by tools/make_font.py from font/letters.txt */\nstatic const struct { unsigned char w; unsigned short r[16]; } g_font[95] = {\n')
        for c in range(32, 127):
            w, v = glyph(chr(c)) if chr(c) in G or c == 32 else glyph('?')
            f.write('{%d,{%s}},%s\n' % (w, ','.join('0x%04x' % x for x in v), '' if c == 92 else ' // '+chr(c)))
        f.write('};\n')

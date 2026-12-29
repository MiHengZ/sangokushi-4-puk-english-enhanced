"""big lettering for the closing picture ("THE END"), drawn here from plain shapes -> src/end.h"""
import os
from PIL import Image, ImageDraw
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); H, S = 72, 17; im = Image.new('1', (420, H), 0); d = ImageDraw.Draw(im); x = 0
box = lambda a, b, c, e: d.rectangle((x+a, b, x+c-1, e-1), fill=1); poly = lambda *p: d.polygon([(x+a, b) for a, b in p], fill=1)
def T():
    box(0, 0, 54, S); box(19, 0, 36, H-0); return 54
def H_():
    box(0, 0, S, H); box(37, 0, 54, H); box(0, 28, 54, 44); return 54
def E_():
    box(0, 0, S, H); box(0, 0, 46, S); box(0, 28, 42, 44); box(0, H-S, 46, H); return 46
def N():
    box(0, 0, S, H); box(41, 0, 58, H); poly((0, 0), (18, 0), (57, H-1), (39, H-1)); return 58
def D():
    global im
    m = Image.new('1', im.size, 0); e = ImageDraw.Draw(m); e.polygon([(x, 0), (x+34, 0), (x+54, 20), (x+54, H-21), (x+34, H-1), (x, H-1)], fill=1); e.polygon([(x+S, S), (x+28, S), (x+37, 27), (x+37, H-28), (x+28, H-1-S), (x+S, H-1-S)], fill=0); im.paste(1, (0, 0), m); return 54
for f in (T, H_, E_, None, E_, N, D): x += (f() + 9) if f else 22
w = x - 9; im = im.crop((0, 0, w, H)); W = (w + 7) // 8; b = im.tobytes()
open(R+'/src/end.h', 'w').write(f'/* made by tools/make_end.py */\n#define END_W {w}\n#define END_H {H}\nstatic const unsigned char g_end_px[{H}][{W}] = {{\n' + '\n'.join('{' + ','.join(str(v) for v in b[y*W:y*W+W]) + '},' for y in range(H)) + '\n};\n'); im.save('/tmp/end.png'); print(w, H)

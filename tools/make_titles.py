"""lettering "Semifinal" and "Final" for tournaments, drawn with Almendra Bold (SIL Open Font License) -> src/titles.h; shading is added by the game add-on"""
import os
from PIL import Image, ImageDraw, ImageFont
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); out = '/* made by tools/make_titles.py */\n'
for name, text, w in (('semi', 'Semifinal', 336), ('final', 'Final', 224)):
    s = 400; F = ImageFont.truetype(R+'/font/Almendra-Bold.ttf', s); f = dict(font=F, features=['-liga', '-dlig'])
    b = ImageDraw.Draw(Image.new('L', (8, 8))).textbbox((0, 0), text, **f); m = Image.new('L', (b[2]-b[0], b[3]-b[1]), 0); ImageDraw.Draw(m).text((-b[0], -b[1]), text, fill=255, **f)
    k = (w-12) / m.width; h = min(92, round(m.height*k*1.3)); m = m.resize((w-12, h), Image.LANCZOS).point(lambda v: 255 if v > 118 else 0).convert('1')
    c = Image.new('1', (w, 112), 0); c.paste(m, (6, (112-h)//2)); d = c.tobytes(); n = w//8
    out += f'static const unsigned char g_t_{name}[112][{n}] = {{\n' + '\n'.join('{'+','.join(map(str, d[y*n:y*n+n]))+'},' for y in range(112)) + '\n};\n'
open(R+'/src/titles.h', 'w').write(out)

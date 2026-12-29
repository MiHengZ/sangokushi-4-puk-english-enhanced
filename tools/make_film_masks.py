"""Which pixels of the opening film's map belong to the seven painted-in place names -> src/film_mask.h
usage: make_film_masks.py San4_op.wmv     (needs ffmpeg, numpy; only yes/no bits are kept, no picture data)"""
import os, subprocess, sys, numpy as np
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
b = subprocess.run(['ffmpeg', '-loglevel', 'error', '-ss', '163.4', '-t', '0.7', '-i', sys.argv[1], '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], stdout=subprocess.PIPE).stdout
M = np.frombuffer(b, np.uint8).reshape(-1, 480, 640, 3).mean(0)
L = {'xiliang': (158, 94, 190, 106), 'nanpi': (340, 109, 372, 122), 'chenliu': (326, 199, 357, 213), 'changan': (239, 217, 271, 231), 'wan': (295, 231, 310, 245), 'changsha': (335, 301, 367, 315), 'beiping': (370, 64, 403, 80)}
out = '/* made by tools/make_film_masks.py: painted-in names on the map of the opening film, one bit per pixel */\n'
for n, (x0, y0, x1, y1) in L.items():
    r = M[y0:y1, x0:x1]
    if n == 'xiliang': m = r.sum(2) < 330
    elif n == 'beiping': m = (r[:, :, 2] > 118) & (r[:, :, 1] > 150)
    elif n == 'changan': m = (r[:, :, 2] > 115) & (r[:, :, 1] > 130)
    else: m = (r[:, :, 1] > 125) & (r[:, :, 2] > 110)
    out += 'static const unsigned long long g_fm_%s[%d] = {%s};\n' % (n, y1-y0, ','.join('0x%xULL' % sum(1 << x for x in range(x1-x0) if v[x]) for v in m))
    if n == 'wan': m[11:, :2] = False                  # that is the river
    if '-v' in sys.argv: print(n); print('\n'.join(''.join('#' if v else '.' for v in q) for q in m))
open(R+'/src/film_mask.h', 'w', newline='\n').write(out)

"""Art with painted-in Japanese -> dumps/art_text/*.png.  use: extract_art.py GAME_DIR OUT_DIR"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from s4lib import *
import numpy as np
from PIL import Image
g, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True)
rd = lambda f: open(f'{g}/{f}.S4', 'rb').read()
P8 = [(0,0,0),(60,60,160),(200,60,40),(200,150,60),(40,120,40),(90,170,200),(230,200,90),(255,255,255)]   # preview colours only
def planar(b, w, h, planes):
    a = np.frombuffer(b[:w//8*planes*h], np.uint8).reshape(h, w//8, planes); bits = np.unpackbits(a[..., None], axis=-1)
    return (bits*np.array([4,2,1] if planes == 3 else [1,6])[None, None, :, None]).sum(2).reshape(h, w)
def sheet(tiles, cols, name, s=3):
    h, w = tiles[0].shape; o = np.zeros((-(-len(tiles)//cols)*(h+4), cols*(w+4), 3), np.uint8)+90; pal = np.array(P8, np.uint8)
    for i, t in enumerate(tiles): y, x = divmod(i, cols); o[y*(h+4)+2:y*(h+4)+2+h, x*(w+4)+2:x*(w+4)+2+w] = pal[t]
    Image.fromarray(o).resize((o.shape[1]*s, o.shape[0]*s), 0).save(f'{out}/{name}.png')
G = ls11_unpack(rd('GRAPH'))[0]; E = rd('HEGRP')
sheet([planar(G[i*0x180:], 32, 32, 3) for i in range(13)], 13, 'command_icons')                     # GRAPH+0, 0x180 each
sheet([planar(G[0x2574+i*0x180:], 32, 32, 3) for i in range(4)], 4, 'seasons')                      # GRAPH+0x2574
for o, w, h, n in ((0x1c80,40,24,'button_ok'), (0x1de8,48,24,'button_cancel'), (0x1f98,56,20,'button_funds')): sheet([planar(G[o:], w, h, 3)], 1, n)
sheet([planar(G[0x2e74+i*0x80:], 32, 16, 2) for i in range(67)], 12, 'captions_map')                 # GRAPH+0x2E74, 0x80 each
sheet([planar(E[0x300+i*0x80:], 32, 16, 2) for i in range(31)], 12, 'captions_battle')               # HEGRP+0x300
for f, i, n in (('PACKGRP2',0,'investment_panel'), ('HIBACK',0,'duel_panel'), ('IMBACK',1,'the_end'), ('LOGO',2,'startup_line')):
    b = rd(f); px, pal, _ = npk_decode(b, npk_find(b)[i]); Image.fromarray(np.array(pal, np.uint8)[px]).save(f'{out}/{n}.png')

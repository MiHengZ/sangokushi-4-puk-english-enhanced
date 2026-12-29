import numpy as np, sys
from PIL import Image
d=open(__import__('os').environ['GAME']+'/San4WPK_unpacked.exe','rb').read()
m=np.fromfile(__import__('os').environ['GAME']+'/MMAP.S4',np.uint8).reshape(1280,1536)
C=[]
for i in range(43):
    r=d[0xf2090+37*i:0xf2090+37*i+37]; C.append((r[:4].decode('cp932','replace'),r[0x22]*16,r[0x23]*16))

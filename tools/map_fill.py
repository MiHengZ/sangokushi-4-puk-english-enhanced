exec(open(''+__import__('os').path.dirname(__import__('os').path.abspath(__file__))+'/map_labels.py').read())
p=np.fromfile(__import__('os').environ['GAME']+'/MMAPPAL.S4',np.uint8)[:768].reshape(256,3)[:,[1,0,2]]
P=p.copy(); P.tofile('pal.bin'); lum=P.min(1)
b=np.zeros_like(m)
for n,x,y in C:
    b[y+12:y+34,x-2:x+50]=2; b[max(y-20,0):y+12,x-2:x+50]=2     # castle, flags' room: never a source
for n,x,y in C:
    one='\0' in n or len(n.encode('cp932','replace'))<4 or n[1:2]=='\x00'
    X0,X1,Y0,Y1=x+15,x+50,y+31,y+50
    s=m[Y0:Y1,X0:X1]; L=lum[s]; Lm=P.max(1)[s]
    w=(L>105); dark=Lm<62
    w[0]=0; g=w.copy()
    for dy in(-1,0,1):
        for dx in(-1,0,1): g|=np.roll(np.roll(w,dy,0),dx,1)
    g2=g.copy()
    for dy in(-1,0,1):
        for dx in(-1,0,1): g2|=np.roll(np.roll(g,dy,0),dx,1)
    mk=g|(g2&dark)
    b[Y0:Y1,X0:X1][mk]=1
print((b==1).sum()); b.tofile('mask.bin')

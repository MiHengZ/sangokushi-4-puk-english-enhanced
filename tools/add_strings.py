"""adds strings that the first extraction left out (no Japanese in them) to dumps/exe_strings.tsv and string_sites.json.  use: add_strings.py UNPACKED_EXE"""
import json,struct,sys,os
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); d=open(sys.argv[1],'rb').read(); B=0x400000
pe=struct.unpack_from('<I',d,0x3c)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; o=pe+24+struct.unpack_from('<H',d,pe+20)[0]
S=[struct.unpack_from('<8sIIII',d,o+40*i) for i in range(n)]
off=lambda v: next(v-B-s[2]+s[4] for s in S if s[2]<=v-B<s[2]+max(s[1],s[3]))
P=R+'/dumps/exe_strings.tsv'; Q=R+'/dumps/string_sites.json'
sj=json.load(open(Q)); rows=open(P,encoding='utf-8').read().rstrip('\n').split('\n'); have={r.split('\t')[0] for r in rows}
for l in open(R+'/tr/strings_en.tsv',encoding='utf-8'):
    v=l.split('\t')[0]
    if l[0]!='4' or v in have and v in sj: continue
    a=int(v,16); k=off(a); t=d[k:d.index(b'\0',k)].decode('cp932'); at=[]
    for s in S:
        b=d[s[4]:s[4]+s[3]]; i=b.find(struct.pack('<I',a))
        while i>=0: at.append(B+s[2]+i); i=b.find(struct.pack('<I',a),i+1)
    print(v,repr(t),[hex(x) for x in at])
    if at:
        sj[v]=at
        if v not in have: rows.append('\t'.join([v,'extra',str(len(t.encode('cp932'))),'',f'{at[0]:X}',t]))
open(P,'w',encoding='utf-8').write('\n'.join(rows)+'\n'); json.dump(sj,open(Q,'w'))

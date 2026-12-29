"""MESSAGE.S4 + PREMSG.S4 -> dumps/messages.tsv (id = block*1000 + number, as used by {jump}/{call})"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from s4lib import *
game, out = sys.argv[1:3]
n = 0
with open(out, 'w', encoding='utf-8', newline='\n') as f:
    f.write('id\tjapanese\n')
    for fn, pre in (('MESSAGE.S4', ''), ('PREMSG.S4', 'P')):
        for b, blk in enumerate(ls11_unpack(open(f'{game}/{fn}', 'rb').read())):
            for i, e in enumerate(msg_split(blk)):
                t = msg_text(e)
                if '{x' in t: print('check', pre, b*1000+i, t[:150])
                f.write(f'{pre}{b*1000+i}\t{t}\n'); n += 1
print(n, 'messages')

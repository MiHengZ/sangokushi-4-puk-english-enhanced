"""checks tr/messages_en.tsv against the Japanese: same conditions, jumps, number of random picks, persons named, length"""
import re, sys, os
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rd = lambda f: dict(l.split('\t')[:2] for l in open(f'{R}/{f}', encoding='utf-8').read().split('\n') if '\t' in l and l[0] != '#')
jp, en = rd('dumps/messages.tsv'), rd('tr/messages_en.tsv'); jp.pop('id', None); bad = 0
def say(*a):
    global bad; bad += 1; print(*a)
for k, e in en.items():
    j = jp.get(k)
    if j is None: say(k, 'no such message'); continue
    if not e.endswith('{end}') : e += '{end}'
    je, ee = j.count('{end}'), e.count('{end}')
    for pat in (r'\{jump \d+\}', r'\{switch [^}]*\}'):
        a, b = sorted(re.findall(pat, j)), sorted(re.findall(pat, e))
        if a != b: say(k, 'differs:', pat, len(a), len(b), set(a) ^ set(b))
    if je != ee: say(k, 'branches', je, ee)
    m = re.search(r'\{switch \$15#(\d+)\}(.*)', e)
    if m:
        n = m[2].count('{end}'); 
        if n < int(m[1]): say(k, 'too few picks', m[1], n)
    jb, eb = j.split('{end}'), e.split('{end}')
    if len(jb) == len(eb):
        for a, b in zip(jb, eb):
            for q in set(re.findall(r'\{\$\w+\.(?:[\w.]*64|32|66)\}|%s|%d', a)) ^ set(re.findall(r'\{\$\w+\.(?:[\w.]*64|32|66)\}|%s|%d', b)): say(k, 'person/place', q, '|', a[:40], '|', b[:70])
    for b in eb:
        t = re.sub(r'\{\$[^}]*\}', 'Xxxxxxx Xxxxx', re.sub(r'\{(if|switch|jump)[^}]*\}', '', b)); t = re.sub(r'\{call \d+\}', 'xxxxxxxxxxxx', t)
        if len(t) > 250 and k[0] != 'P': say(k, 'long', len(t))
        if re.search(r'[^\x20-\x7e]', t): say(k, 'character', re.search(r'[^\x20-\x7e]', t)[0])
print(len(en), 'of', len(jp), 'translated;', bad, 'remarks; missing:', ' '.join(k for k in jp if k not in en)[:1500])

#!/usr/bin/env python3
"""A rajz (.kicad_sch) szimbólumainak Footprint-mezője hivatkozás szerint (D67: a kézi lapnál a rajz a forrás).

Használat: schfp.py <rajz.kicad_sch> '<json>'   – json: {"REF": "Könyvtár:Footprint", ...}; helyben ír.
"""
import json
import re
import sys

path, spec = sys.argv[1], json.loads(sys.argv[2])
s = open(path, encoding='utf-8').read()


def blocks(s):
    i = 0
    while True:
        i = s.find('\n\t(symbol\n', i)
        if i < 0:
            return
        d, j = 0, i + 1
        while True:
            if s[j] == '(':
                d += 1
            elif s[j] == ')':
                d -= 1
                if d == 0:
                    break
            j += 1
        yield i, j + 1
        i = j


out, last, done = [], 0, []
for a, e in blocks(s):
    blk = s[a:e]
    m = re.search(r'\(property "Reference" "([^"]+)"', blk)
    if m and m.group(1) in spec:
        nb, k = re.subn(r'\(property "Footprint" "[^"]*"', '(property "Footprint" "%s"' % spec[m.group(1)], blk, count=1)
        if k:
            done.append(m.group(1))
            out += [s[last:a], nb]
            last = e
out.append(s[last:])
open(path, 'w', encoding='utf-8').write(''.join(out))
missing = sorted(set(spec) - set(done))
print(path.split('/')[-1], 'átírva:', sorted(done), ('HIÁNYZIK: %s' % missing) if missing else '')

#!/usr/bin/env python3
"""Fordított testű sorkapocs-footprint a KiCad-könyvtáriból (Pali, 2026-11-08 – D106).

A KiCad-os Phoenix MKDS „Horizontal” footprintjeiben a vezetékbemenet a +y oldalon van; a NYÁK-jainkon
a sorkapcsok így a lap közepe felé néztek. Itt a test (rajz, udvar, felirat) a lábsorra tükröződik (y → −y),
a padok a helyükön maradnak, a 3D-modell 180°-kal elfordul és visszatolódik a lábakra. A sorkapocs lábai
egyenértékűek, ezért ez ugyanaz, mint a valódi alkatrész 180°-kal elfordítva – a huzalozás nem változik.

Használat: sorkapocs_fordit.py <forrás.kicad_mod> <cél.kicad_mod> <lábszám> <lábtáv mm>
"""
import re
import sys

src, dst, n, pitch = sys.argv[1], sys.argv[2], int(sys.argv[3]), float(sys.argv[4])
s = open(src, encoding='utf-8').read()


def parse(s, i=0):
    """Minimális S-kifejezés-olvasó: (lista, következő index)."""
    out = []
    while i < len(s):
        c = s[i]
        if c == '(':
            sub, i = parse(s, i + 1)
            out.append(sub)
        elif c == ')':
            return out, i + 1
        elif c.isspace():
            i += 1
        elif c == '"':
            j = i + 1
            while s[j] != '"':
                j += 2 if s[j] == '\\' else 1
            out.append(s[i:j + 1])
            i = j + 1
        else:
            j = i
            while j < len(s) and not s[j].isspace() and s[j] not in '()':
                j += 1
            out.append(s[i:j])
            i = j
    return out, i


def dump(x, ind=0):
    if not isinstance(x, list):
        return x
    if all(not isinstance(e, list) for e in x):
        return '(' + ' '.join(x) + ')'
    pad = '\t' * (ind + 1)
    head = [e for e in x if not isinstance(e, list)]
    parts = '(' + ' '.join(head)
    for e in x:
        if isinstance(e, list):
            parts += '\n' + pad + dump(e, ind + 1)
    return parts + '\n' + '\t' * ind + ')'


def fmt(v):
    t = ('%.6f' % v).rstrip('0').rstrip('.')
    return '0' if t in ('-0', '') else t


def mirror(node):
    """y → −y minden koordinátán (start/end/center/mid/at/xy), kivéve a padokat és a 3D-modellt."""
    if not isinstance(node, list) or not node:
        return
    if node[0] in ('pad', 'model'):
        return
    if node[0] in ('start', 'end', 'center', 'mid', 'at', 'xy') and len(node) >= 3:
        node[2] = fmt(-float(node[2]))
        return
    for e in node:
        mirror(e)


tree, _ = parse(s)
fp = tree[0]
name = re.sub(r'_Horizontal$', '_Horizontal_Flipped', fp[1].strip('"'))
fp[1] = '"%s"' % name
for e in fp[2:]:
    if isinstance(e, list) and e and e[0] == 'descr':
        e[1] = e[1][:-1] + ' – test a lábsorra tükrözve (a vezetékbemenet a −y oldalon; D106)"'
    if isinstance(e, list) and e and e[0] == 'property' and e[1] == '"Description"':
        e[2] = e[2][:-1] + ' – test a lábsorra tükrözve (a vezetékbemenet a −y oldalon; D106)"'
    if isinstance(e, list) and e and e[0] == 'model':
        for sub in e[2:]:
            if isinstance(sub, list) and sub[0] == 'offset':
                sub[1] = ['xyz', fmt((n - 1) * pitch), '0', '0']
            if isinstance(sub, list) and sub[0] == 'rotate':
                sub[1] = ['xyz', '0', '0', '180']
    else:
        mirror(e)
open(dst, 'w', encoding='utf-8').write(dump(fp) + '\n')
print('ok', name)

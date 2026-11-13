#!/usr/bin/env python3
"""Mérőpontok (Connector:TestPoint) felvétele a rajz gyökérlapjára (D106 – Pali: „ha bekapcsolom és nem megy,
hol mérjek multiméterrel?”).

Minden mérőpont egy sorban, 12,7 mm-enként; a táphálóra a lapon már használt tápszimbólum (azonos lib_id + érték)
másolata kerül a mérőpont lábára (a lábak egy pontban → összekötve), jelvezetékre helyi címke.

Használat: schtp.py <rajz.kicad_sch> <projekt> <x0> <y0> '<json>'
  json: [["TP8", "+5V_BUCK", "pwr"], ["TP11", "CHIP_EN", "label"], ...]   – helyben ír
"""
import json
import re
import sys
import uuid

path, project, x0, y0, spec = sys.argv[1], sys.argv[2], float(sys.argv[3]), float(sys.argv[4]), json.loads(sys.argv[5])
s = open(path, encoding='utf-8').read()
TEMPLATE_SRC = __file__.replace('gen/schtp.py', 'vezerlo/vezerlo.kicad_sch')
tsrc = open(TEMPLATE_SRC, encoding='utf-8').read()
root = re.search(r'\n\t\(uuid "([^"]+)"\)', s).group(1)
G = 1.27


def block(text, start):
    start = text.index('(', start)
    d, j = 0, start
    while True:
        if text[j] == '(':
            d += 1
        elif text[j] == ')':
            d -= 1
            if d == 0:
                return text[start:j + 1]
        j += 1


def symbols(text):
    i = 0
    while True:
        i = text.find('\n\t(symbol\n', i)
        if i < 0:
            return
        b = block(text, i + 1)
        yield b
        i += len(b) + 2


def shift(blk, dx, dy, rot=None):
    first = [True]

    def f(m):
        x, y = float(m.group(1)) + dx, float(m.group(2)) + dy
        r = m.group(3)
        if first[0] and rot is not None:
            r = ' %d' % rot
        first[0] = False
        return '(at %s %s%s)' % (fmt(x), fmt(y), r or '')
    return re.sub(r'\(at (-?[\d.]+) (-?[\d.]+)((?: -?[\d.]+)?)\)', f, blk)


def fmt(v):
    return ('%.4f' % v).rstrip('0').rstrip('.')


def fresh_uuids(blk):
    return re.sub(r'\(uuid "[^"]+"\)', lambda m: '(uuid "%s")' % uuid.uuid4(), blk)


def set_ref(blk, ref):
    blk = re.sub(r'\(property "Reference" "[^"]*"', '(property "Reference" "%s"' % ref, blk, count=1)
    blk = re.sub(r'\(reference "[^"]*"\)', '(reference "%s")' % ref, blk)
    return blk


def set_instances(blk):
    return re.sub(r'\(instances\s*\(project "[^"]*"\s*\(path "[^"]*"',
                  '(instances\n\t\t\t(project "%s"\n\t\t\t\t(path "/%s"' % (project, root), blk, flags=re.S)


# a TestPoint-sablon (a vezérlő TP2-je) és a könyvtári szimbólum
tp_tpl = next(b for b in symbols(tsrc) if '(property "Reference" "TP2"' in b)
tp_at = re.search(r'\(at (-?[\d.]+) (-?[\d.]+)', tp_tpl)
tp_xy = float(tp_at.group(1)), float(tp_at.group(2))
if '(symbol "Connector:TestPoint"' not in s:
    k = tsrc.find('\t\t(symbol "Connector:TestPoint"')
    libdef = block(tsrc, k)
    s = s.replace('\t(lib_symbols\n', '\t(lib_symbols\n\t\t' + libdef + '\n', 1)
pwr_nums = [int(r) for r in re.findall(r'\(reference "#PWR(\d+)"\)', s)]
next_pwr = max(pwr_nums) + 1 if pwr_nums else 1
new = []
x = round(x0 / G) * G
y = round(y0 / G) * G
for ref, net, kind in spec:
    if kind == 'pwr':
        tpl = next((b for b in symbols(s) if re.search(r'\(lib_id "power:[^"]+"\)', b)
                    and re.search(r'\(property "Value" "%s"' % re.escape(net), b)), None)
        if tpl is None:
            raise SystemExit('nincs tápszimbólum ehhez: ' + net)
        at = re.search(r'\(at (-?[\d.]+) (-?[\d.]+)( -?[\d.]+)?\)', tpl)
        prot = int(float((at.group(3) or ' 0').strip()))
        pb = shift(tpl, x - float(at.group(1)), y - float(at.group(2)), 0 if prot in (0, 180) else prot)
        pb = set_ref(fresh_uuids(pb), '#PWR%03d' % next_pwr)
        next_pwr += 1
        new.append('\t' + set_instances(pb))
        down = 'GND' in net and not net.startswith('+')
        rot = 0 if down else 180          # a mérőpont köre a tápszimbólummal ellentétes oldalra
    else:
        new.append('\t(label "%s"\n\t\t(at %s %s 0)\n\t\t(effects\n\t\t\t(font\n\t\t\t\t(size 1.27 1.27)\n\t\t\t)\n'
                   '\t\t\t(justify left bottom)\n\t\t)\n\t\t(uuid "%s")\n\t)' % (net, fmt(x), fmt(y), uuid.uuid4()))
        rot = 180
    tb = shift(tp_tpl, x - tp_xy[0], y - tp_xy[1], rot)
    tb = set_ref(fresh_uuids(tb), ref)
    tb = re.sub(r'\(property "Value" "[^"]*"', '(property "Value" "%s"' % net, tb, count=1)
    new.append('\t' + set_instances(tb))
    x += 12.7
note = ('\t(text "Mérőpontok (D106): ha bekapcsolva nem működik, itt érdemes multiméterrel mérni"\n'
        '\t\t(exclude_from_sim no)\n\t\t(at %s %s 0)\n\t\t(effects\n\t\t\t(font\n\t\t\t\t(size 1.27 1.27)\n\t\t\t)\n'
        '\t\t\t(justify left bottom)\n\t\t)\n\t\t(uuid "%s")\n\t)') % (fmt(round(x0 / G) * G), fmt(round(y0 / G) * G - 10.16), uuid.uuid4())
k = s.rfind('\n\t(sheet_instances')
if k < 0:
    k = s.rfind('\n\t(embedded_fonts')
s = s[:k] + '\n' + '\n'.join(new + [note]) + s[k:]
open(path, 'w', encoding='utf-8').write(s)
print(path.split('/')[-1], 'új mérőpontok:', [r for r, _, _ in spec])

#!/usr/bin/env python3
"""JLCPCB-beültetéshez (PCBA) BOM + CPL laponként: bom/beszerzes.csv + a NYÁK-ból kiírt pozíciófájl → out/pcba/

- BOM (JLC-formátum): Comment, Designator, Footprint, LCSC Part # – csak a felső oldali SMD-k (a THT-t kézzel
  forrasztjuk); az LCSC-cikkszám a beszerzési listából, a TI-rendeléses tételeknél az ott megadott LCSC-tartalék.
- CPL: Designator, Mid X, Mid Y, Layer, Rotation (kicad-cli pcb export pos, csak SMD, DNP nélkül).
A kézben lévő alkatrészekhez (STM32L433, 74HCT14 …) nincs LCSC-szám – ezeket a JLC-felületen kell párosítani vagy
kihagyni (és kézzel beültetni).

Használat: python3 gen/jlc_pcba.py [lap ...]
"""
import csv
import os
import re
import subprocess
import sys

H = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
os.chdir(H)
LAPOK = sys.argv[1:] or ['vezerlo', 'led-modul', 'rele-modul', 'bemeneti-modul']
os.makedirs('out/pcba', exist_ok=True)


def expand(refs):
    out = []
    for r in refs.split():
        m = re.match(r'^([A-Z]+)(\d+)-([A-Z]*)(\d+)$', r)
        if m:
            out += ['%s%d' % (m.group(1), i) for i in range(int(m.group(2)), int(m.group(4)) + 1)]
        else:
            out.append(r)
    return out


# ref → (érték, LCSC) laponként
lcsc = {b: {} for b in LAPOK}
for row in csv.DictReader(open('bom/beszerzes.csv', encoding='utf-8')):
    code = row['Kód'] if row['Forrás'] == 'LCSC' else ''
    if row['Forrás'] == 'TI-rendelés':
        m = re.search(r'LCSC (C\d+)', row['Alternatíva'])
        code = m.group(1) if m else ''
    for item in row['Mire'].split(';'):
        m = re.match(r'\s*(.*?) ×\d+ \((.*)\)\s*$', item)
        if not m:
            continue
        val = m.group(1)
        for part in m.group(2).split(','):
            bits = part.split()
            if not bits:
                continue
            board, refs = bits[0], ' '.join(bits[1:])
            if board in lcsc:
                for r in expand(refs):
                    lcsc[board][r] = (val, code, row['Forrás'])

K = ['flatpak', 'run', '--command=kicad-cli', 'org.kicad.KiCad']
for b in LAPOK:
    pos = 'out/pcba/%s-pos.csv' % b
    subprocess.run(K + ['pcb', 'export', 'pos', '--side', 'front', '--format', 'csv', '--units', 'mm', '--smd-only',
                        '--exclude-dnp', '-o', pos, '%s/%s.kicad_pcb' % (b, b)], check=True, capture_output=True)
    placed = list(csv.DictReader(open(pos, encoding='utf-8')))
    groups, missing = {}, []
    with open('out/pcba/%s-cpl.csv' % b, 'w', newline='', encoding='utf-8') as f:
        w = csv.writer(f)
        w.writerow(['Designator', 'Mid X', 'Mid Y', 'Layer', 'Rotation'])
        for p in placed:
            ref = p['Ref']
            if ref.startswith(('TP', 'H', 'JP')):          # mérőpont, furat, forrasztó-áthidaló: nincs alkatrész
                continue
            w.writerow([ref, p['PosX'] + 'mm', p['PosY'] + 'mm', 'Top', p['Rot']])
            val, code, src = lcsc[b].get(ref, (p['Val'], '', 'nincs a listán'))
            if not code:
                missing.append('%s (%s, %s)' % (ref, val, src))
            groups.setdefault((val, p['Package'], code), []).append(ref)
    with open('out/pcba/%s-bom.csv' % b, 'w', newline='', encoding='utf-8') as f:
        w = csv.writer(f)
        w.writerow(['Comment', 'Designator', 'Footprint', 'LCSC Part #'])
        for (val, pkg, code), refs in sorted(groups.items(), key=lambda kv: kv[1][0]):
            w.writerow([val, ','.join(sorted(refs, key=lambda r: (re.sub(r'\d', '', r), int(re.sub(r'\D', '', r) or 0)))),
                        pkg, code])
    print('%s: %d alkatrész, %d BOM-sor; LCSC-szám nélkül %d: %s' % (b, sum(len(v) for v in groups.values()),
                                                                     len(groups), len(missing), ', '.join(missing)))

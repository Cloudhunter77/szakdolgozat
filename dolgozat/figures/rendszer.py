#!/usr/bin/env python3
"""A 3. fejezet rendszerábrái (draw.io, 2 lap): 1. rendszer-blokkdiagram, 2. a modulbusz bekötése.

Kimenet: dolgozat/figures/rendszer.drawio (felülírja). Export: make abrak → figures/rendszer-blokk.pdf, rendszer-busz.pdf
Futtatás: python3 dolgozat/figures/rendszer.py
Ha az ábrát draw.io-ban kézzel átszerkeszted, onnantól a .drawio a forrás – ezt ne futtasd újra (mint a D67-nél).

Betűméret: ~840 px széles lap → \\textwidth (425 pt), szorzó ~0,5 → 15 px ≈ 7,6 pt.
"""
import os
from xml.sax.saxutils import escape

DOBOZ = 'rounded=1;whiteSpace=wrap;html=1;arcSize=10;spacingLeft=4;spacingRight=4;fontSize=15;'
KEK = 'fillColor=#dae8fc;strokeColor=#6c8ebf;'
ZOLD = 'fillColor=#d5e8d4;strokeColor=#82b366;'
SZURKE = 'fillColor=#f5f5f5;strokeColor=#999999;fontColor=#333333;'
SARGA = 'fillColor=#fff2cc;strokeColor=#d6b656;'
KERET = 'rounded=1;whiteSpace=wrap;html=1;arcSize=4;dashed=1;fillColor=none;strokeColor=#666666;verticalAlign=top;' \
        'align=left;spacingLeft=8;spacingTop=4;fontSize=15;fontStyle=1;'
SZOVEG = 'text;html=1;whiteSpace=wrap;align=center;verticalAlign=middle;fontSize=13;'
EL = 'edgeStyle=none;rounded=0;html=1;endArrow=none;exitPerimeter=0;entryPerimeter=0;fontSize=13;'


class Lap:
    def __init__(self, nev, lid):
        self.nev, self.lid, self.cellak, self.w, self.h, self.n = nev, lid, [], 0, 0, 0

    def doboz(self, cid, szoveg, x, y, w, h, stilus):
        self.cellak.append(
            f'        <mxCell id="{cid}" value="{escape(szoveg, {chr(34): "&quot;"})}" style="{stilus}" vertex="1" parent="1">\n'
            f'          <mxGeometry x="{x}" y="{y}" width="{w}" height="{h}" as="geometry" />\n        </mxCell>\n')
        self.w, self.h = max(self.w, x + w), max(self.h, y + h)

    def el(self, forras, cel, ki, be, felirat='', extra=''):
        """Egyenes él: ki/be = (x, y) arány a forrás / cél dobozán."""
        self.n += 1
        self.cellak.append(
            f'        <mxCell id="e{self.n}" value="{escape(felirat)}" style="{EL}{extra}exitX={ki[0]};exitY={ki[1]};'
            f'entryX={be[0]};entryY={be[1]};" edge="1" parent="1" source="{forras}" target="{cel}">\n'
            f'          <mxGeometry relative="1" as="geometry" />\n        </mxCell>\n')

    def xml(self):
        return (f'  <diagram id="{self.lid}" name="{escape(self.nev)}">\n'
                f'    <mxGraphModel dx="1400" dy="600" grid="1" gridSize="10" guides="1" tooltips="1" connect="1" arrows="1" '
                f'fold="1" page="1" pageScale="1" pageWidth="{self.w + 20}" pageHeight="{self.h + 20}" math="0" shadow="0">\n'
                f'      <root>\n        <mxCell id="0" />\n        <mxCell id="1" parent="0" />\n'
                + ''.join(self.cellak) + '      </root>\n    </mxGraphModel>\n  </diagram>\n')


def blokk():
    """Rendszer-blokkdiagram: okosotthon-szoftver → helyi hálózat → node (vezérlő + modulok) → terhelések."""
    L = Lap('Rendszer', 'rendszer-blokk')
    L.doboz('ha', '<b>Okosotthon-szoftver</b><br>(pl. Home Assistant)', 270, 20, 300, 60, DOBOZ + KEK)
    L.doboz('net', '<b>Helyi hálózat</b> – Matter, Thread / Wi-Fi / Ethernet', 20, 120, 800, 50, DOBOZ + KEK)
    L.el('ha', 'net', (0.5, 1), (0.5, 0))
    L.doboz('node', 'Node', 20, 210, 660, 150, KERET)
    L.doboz('vez', '<b>Vezérlő</b><br>Matter-híd', 40, 250, 140, 80, DOBOZ + ZOLD)
    for i, (cid, nev) in enumerate([('led', 'LED-modul'), ('rele', 'Relémodul'), ('bem', 'Bemeneti modul')]):
        L.doboz(cid, f'<b>{nev}</b>', 220 + 150 * i, 250, 130, 80, DOBOZ + ZOLD)
    L.el('vez', 'led', (1, 0.5), (0, 0.5), 'busz')
    L.el('led', 'rele', (1, 0.5), (0, 0.5))
    L.el('rele', 'bem', (1, 0.5), (0, 0.5))
    L.el('vez', 'net', (0.5, 0), (0.1125, 1))
    L.doboz('tov', 'további<br>node-ok', 710, 250, 110, 80, DOBOZ + SZURKE + 'dashed=1;')
    L.el('tov', 'net', (0.5, 0), (0.93125, 1), extra='dashed=1;')
    for i, (cid, src, nev) in enumerate([('t1', 'led', 'LED-szalagok'), ('t2', 'rele', 'Fogyasztók<br>(230 V)'),
                                         ('t3', 'bem', 'Érzékelők')]):
        L.doboz(cid, nev, 220 + 150 * i, 400, 130, 56, DOBOZ + SZURKE)
        L.el(src, cid, (0.5, 1), (0.5, 0))
    return L


def busz():
    """A modulbusz: négy vezeték a láncon, minden lapon CAN-adó-vevő, 120 Ω-os lezárás a lánc két végén."""
    L = Lap('Modulbusz', 'rendszer-busz')
    szel, mag, y0, lepes = 150, 190, 20, 215
    xs = [20 + lepes * i for i in range(4)]
    lapok = [('vez', '<b>Vezérlő</b>', True), ('led', '<b>LED-modul</b>', False),
             ('rele', '<b>Relémodul</b>', False), ('bem', '<b>Bemeneti modul</b>', True)]
    for x, (cid, cim, vege) in zip(xs, lapok):
        L.doboz(cid, cim, x, y0, szel, mag, DOBOZ + ZOLD + 'verticalAlign=top;spacingTop=6;')
        L.doboz(cid + '_can', 'CAN RX/TX', x + 15, y0 + 40, szel - 30, 30, DOBOZ + 'fillColor=#ffffff;strokeColor=#82b366;fontSize=13;')
        if vege:
            L.doboz(cid + '_lez', 'lezárás: 120 Ω', x + 15, y0 + 78, szel - 30, 30,
                    DOBOZ + 'fillColor=#ffffff;strokeColor=#82b366;fontSize=13;')
    vezetekek = [('5 V', 0.66), ('GND', 0.75), ('CAN_H', 0.84), ('CAN_L', 0.93)]
    for a, b in [('vez', 'led'), ('led', 'rele'), ('rele', 'bem')]:
        for nev, f in vezetekek:
            L.el(a, b, (1, f), (0, f), nev if a == 'vez' else '', 'labelBackgroundColor=#ffffff;fontSize=12;')
    return L


def main():
    lapok = [blokk(), busz()]
    ki = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'rendszer.drawio')
    with open(ki, 'w', encoding='utf-8') as f:
        f.write('<mxfile host="app.diagrams.net">\n' + ''.join(l.xml() for l in lapok) + '</mxfile>\n')
    print(f'{ki}: {len(lapok)} lap')


if __name__ == '__main__':
    main()

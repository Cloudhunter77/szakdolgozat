#!/usr/bin/env python3
"""A követelményfa draw.io-ábrája (D119–D122): 1 lap az egész fa + 7 lap ágonként.

Forrás: docs/kovetelmeny-fa.md. Kimenet: dolgozat/figures/kovetelmenyfa.drawio (felülírja).
Futtatás: python3 dolgozat/figures/kovetelmenyfa.py
Ha az ábrát draw.io-ban kézzel átszerkeszted, onnantól a .drawio a forrás – ezt ne futtasd újra (mint a D67-nél).

Az ágankénti lapokon a levél alatt szürkén a v1 megoldásai, sárga szaggatott keretben a v1 határai.
"""
import os
from xml.sax.saxutils import escape

GYOKER = 'Moduláris okosotthon platform'

# (azonosító, név, [(levél-azonosító, levél neve, [megoldások], [határok])])
FA = [
    ('A', 'Olcsó', [
        ('A1', 'Olcsó alkatrészek és beszerzés',
         ['Kézben lévő készlet (STM32L433, relék)', 'Egy rendelés: NYÁK + alkatrészek',
          'Stencil + saját beültetés'], []),
        ('A2', 'Csak az kerül rá, ami kell',
         ['Ethernet opcionálisan beültetve', 'Csak össz-áram mérés',
          'Leválasztás csak a LED-modulon', 'Fogyasztásmérés, PoE: v2'], []),
        ('A3', 'Olcsó bővíthetőség',
         ['Beültetés nélküli helyek', 'LoRa, bővítő csatlakozó', 'Mérőpontok, EMC-alkatrészek helye'], []),
        ('A4', 'Egyszer tervezve, sokszor felhasználva',
         ['Közös modulmag', 'Egy NYÁK-méret (86,5 × 68 mm)', 'Egy ház mind a négy laphoz'], []),
    ]),
    ('B', 'Kompatibilis, gyártófüggetlen', [
        ('B1', 'Szabványos okosotthon-protokoll',
         ['Matter-híd (Aggregator + Bridged Node)', 'Bármely Matter-vezérlővel'], []),
        ('B2', 'Többféle hálózat', ['Thread', 'Wi-Fi', 'Ethernet', 'LoRa'], []),
        ('B3', 'Nyitott modulbusz',
         ['CAN, CANopen-fogalmakkal', 'Egységes regisztertábla', 'MCU-független protokoll'], []),
        ('B4', 'Szabványos terhelés és érzékelők',
         ['12/24 V-os LED-szalag: RGB, CCT, egyszínű', 'Kapcsoló- és analóg érzékelők',
          'Külső I²C-érzékelő'], []),
    ]),
    ('C', 'Könnyen üzembe helyezhető és bővíthető', [
        ('C1', 'Modulra bontás',
         ['Egy modul = egy feladat', 'Közös modulmag', 'Több bemenet → még egy modul',
          'Vezérlő a lánc végén vagy közepén'], []),
        ('C2', 'Automatikus csatlakozás',
         ['Címkiosztás UID alapján', 'A modul leírja magát', 'Új modul újrapárosítás nélkül',
          'Kiesett modul: „nem elérhető”'], []),
        ('C3', 'Egy helyről karbantartható',
         ['Firmware-frissítés a buszon', 'Diagnosztika a regisztertáblából'], []),
    ]),
    ('D', 'Megbízható, jó minőségű működés', [
        ('D1', 'Egy rész kiesése nem állítja le a többit',
         ['A modul tartja az állapotát', 'Internet nélkül is működik', 'eFuse a buszon',
          'Áramszünet után Matter szerint'], []),
        ('D2', 'Azonnali reakció', ['A modul magától jelez eseményt'], []),
        ('D3', 'Jó minőségű kimenet',
         ['PWM 20 kHz felett', 'Sima halványítás kis fényerőn', 'Bekapcsoláskor nincs villanás'], []),
        ('D4', 'Hibafelismerés, öndiagnosztika',
         ['Kiégett biztosíték, átütött FET, hiányzó szalag', 'Hőmérés', 'Tápfeszültségek mérése'], []),
    ]),
    ('E', 'Biztonságos', [
        ('E1', 'Érintésvédelem',
         ['Törpefeszültség (SELV, 12–26 V)', '230 V csak a relémodulon, ≥ 8 mm-re', 'Relémodul elosztódobozban'], []),
        ('E2', 'Tűzvédelem',
         ['1. Biztosítékok: ≤ 10 A csatornánként, ≤ 15 A összesen', '2. Hardveres túláram-lekapcsolás', '3. Firmware-hőmérés'], []),
        ('E3', 'Biztonságos alapállapot',
         ['Bekapcsoláskor minden kimenet KI', 'Firmware nélkül is KI', 'Ismeretlen modultípus → KI',
          '12 V-on a 24 V-os relé tiltva'], []),
        ('E4', 'Védelem hibás bekötés ellen',
         ['Fordított polaritás: N-FET', 'Busz-zárlat: eFuse, 2 A', 'LED-modul leválasztva a busztól'], []),
    ]),
    ('F', 'Beépíthető', [
        ('F1', 'Szabványos házban, elosztószekrényben',
         ['DIN-sín, 4 modulszélesség', 'Egyelőre 3D-nyomtatott házban', 'Modulok rövid láncban'], []),
        ('F2', 'Egyszerű bekötés a terepen',
         ['Felül táp és busz, alul terepi csatlakozók', 'Sorkapocs érvéghüvellyel',
          'Érzékelőnként külön csatlakozó', 'A busz és az érzékelő nem dugható össze'], []),
        ('F3', 'Beépítve is működik a rádió',
         ['Külső antennás modul fém szekrénybe', 'Az antenna alatt nincs réz', 'Vagy Ethernet'], []),
        ('F4', 'Beépítve is látható az állapot',
         ['Állapot-LED-ek fényvezetővel', 'RGB- és táp-LED a vezérlőn', 'Csatornánkénti LED-ek'], []),
    ]),
    ('G', 'Megvalósítható a határidőig', [
        ('G1', 'Kész, ismert alapokra épül',
         ['Matter-fejlesztőkészlet kész példákkal'], []),
        ('G2', 'Egyszerű v1', ['Ami nem fér bele: v2', 'Az audió kimaradt'], []),
        ('G3', 'Saját kézzel gyártható és beültethető',
         ['4 réteg, SMD csak felül', 'Stencil + reflow-kemence', 'A gyártó szabályai szerint',
          'Mérőpontok az élesztéshez'], []),
        ('G4', 'Fokozatosan bemutatható',
         ['Hardveren tesztelt mérföldkövek', 'ESPHome-demó', 'Matter/Thread a Home Assistantben',
          '(+ A4: közös modulmag)'], []),
    ]),
]

import re
import textwrap

# Betűméret: a dolgozatban 7,5–9 pt legyen. Az ágankénti lap ~820 px széles → \textwidth (150 mm ≈ 425 pt),
# a szorzó ~0,52, így 15 px ≈ 7,8 pt. Az áttekintő ~1355 px → elforgatva \textheight-ra (~680 pt), ~0,5 → 15 px ≈ 7,5 pt.
KEK = 'fillColor=#dae8fc;strokeColor=#6c8ebf;'
DOBOZ = 'rounded=1;whiteSpace=wrap;html=1;arcSize=10;spacingLeft=4;spacingRight=4;'
# Az élek töréspontjait a szkript adja meg (edgeStyle=none), így a draw.io nem vezeti át őket máshol.
EL = 'edgeStyle=none;rounded=0;html=1;endArrow=none;exitPerimeter=0;entryPerimeter=0;'


def stilus(betu, extra=''):
    return DOBOZ + f'fontSize={betu};' + extra


MEGOLDAS = 'fillColor=#f5f5f5;strokeColor=#999999;fontColor=#333333;'
HATAR = 'fillColor=#fff2cc;strokeColor=#d6b656;dashed=1;fontStyle=2;'


def magassag(szoveg, szel, betu, minimum):
    """Becsült dobozmagasság: Helvetica átlagos betűszélessége ~0,56 × betűméret, sormagasság ~1,2 ×."""
    tiszta = re.sub(r'<[^>]+>', '', szoveg)
    sor = len(textwrap.wrap(tiszta, max(8, int((szel - 14) / (0.56 * betu)))))
    return max(minimum, int(sor * betu * 1.2 + 16))


class Lap:
    def __init__(self, nev, lid):
        self.nev, self.lid, self.cellak, self.w, self.h, self.hely = nev, lid, [], 0, 0, {}

    def doboz(self, cid, szoveg, x, y, w, h, stilus):
        self.cellak.append(
            f'        <mxCell id="{cid}" value="{escape(szoveg, {chr(34): "&quot;"})}" style="{stilus}" vertex="1" parent="1">\n'
            f'          <mxGeometry x="{x}" y="{y}" width="{w}" height="{h}" as="geometry" />\n        </mxCell>\n')
        self.w, self.h = max(self.w, x + w), max(self.h, y + h)
        self.hely[cid] = (x, y, w, h)

    def _el(self, forras, cel, ki, be, pontok):
        pp = ''.join(f'<mxPoint x="{px}" y="{py}" />' for px, py in pontok)
        self.cellak.append(
            f'        <mxCell id="e{cel}" style="{EL}exitX={ki[0]:.4f};exitY={ki[1]};entryX={be[0]};entryY={be[1]};" '
            f'edge="1" parent="1" source="{forras}" target="{cel}">\n'
            f'          <mxGeometry relative="1" as="geometry"><Array as="points">{pp}</Array></mxGeometry>\n        </mxCell>\n')

    def el_le(self, forras, cel):
        """Szülő alja közép → le a két sor közé → vízszintesen → a gyerek teteje közép."""
        fx, fy, fw, fh = self.hely[forras]
        cx, cy, cw, ch = self.hely[cel]
        kozep = (fy + fh + cy) / 2
        self._el(forras, cel, (0.5, 1), (0.5, 0), [(fx + fw / 2, kozep), (cx + cw / 2, kozep)])

    def el_oldalt(self, forras, cel, dx):
        """Szülő alja, a bal szélétől dx-re → függőlegesen le → vízszintesen a gyerek bal oldalának közepére."""
        fx, fy, fw, fh = self.hely[forras]
        cx, cy, cw, ch = self.hely[cel]
        self._el(forras, cel, (dx / fw, 1), (0, 0.5), [(fx + dx, cy + ch / 2)])

    def xml(self):
        return (f'  <diagram id="{self.lid}" name="{escape(self.nev)}">\n'
                f'    <mxGraphModel dx="1400" dy="600" grid="1" gridSize="10" guides="1" tooltips="1" connect="1" arrows="1" '
                f'fold="1" page="1" pageScale="1" pageWidth="{self.w + 20}" pageHeight="{self.h + 20}" math="0" shadow="0">\n'
                f'      <root>\n        <mxCell id="0" />\n        <mxCell id="1" parent="0" />\n'
                + ''.join(self.cellak) + '      </root>\n    </mxGraphModel>\n  </diagram>\n')


def tord(szoveg):
    """Ne törjön a szám és a mértékegység között, se a rövid kötőjeles szavakban (N-FET, 24 V-os, mm-re)."""
    szoveg = re.sub(r'(\d) (V|A|W|mm|kHz)\b', '\\1\u00a0\\2', szoveg)
    szoveg = re.sub(r'([≤≥→]) ', '\\1\u00a0', szoveg)
    return ' '.join(f'<span style="white-space:nowrap">{t}</span>' if '-' in t and len(t) <= 9 else t
                    for t in szoveg.split(' '))


def cimke(azon, nev):
    return f'<b>{azon}</b> – {tord(nev)}'


def attekinto():
    """Az egész fa: gyökér, 7 ág, a levelek az águk alatt egymás alatt (a dolgozatban elforgatva, egész oldalon)."""
    lap = Lap('Követelményfa', 'kovetelmenyfa')
    agw, lw, beh, lepes, betu = 175, 160, 26, 190, 15
    teljes = 20 + lepes * (len(FA) - 1) + agw
    lap.doboz('R0', GYOKER, (teljes + 20) // 2 - 150, 20, 300, 56, stilus(18, 'fontStyle=1;' + KEK))
    agh = max(magassag(cimke(a, n), agw, 16, 56) for a, n, _ in FA)
    lh = max(magassag(cimke(la, ln), lw, betu, 50) for _, _, lev in FA for la, ln, _, _ in lev)
    for k, (azon, nev, levelek) in enumerate(FA):
        x = 20 + lepes * k
        lap.doboz(azon, cimke(azon, nev), x, 130, agw, agh, stilus(16))
        lap.el_le('R0', azon)
        for j, (lazon, lnev, _, _) in enumerate(levelek):
            lap.doboz(lazon, cimke(lazon, lnev), x + beh, 130 + agh + 25 + (lh + 12) * j, lw, lh, stilus(betu))
            lap.el_oldalt(azon, lazon, beh / 2)
    return lap


def ag_lap(azon, nev, levelek):
    """Egy ág külön fája: az ág, alatta a levelek egy sorban, a levelek alatt a megoldások és a határok."""
    lap = Lap(f'{azon} – {nev}', f'ag-{azon}')
    lw, res, beh, lbetu, mbetu = 180, 20, 26, 16, 15
    teljes = len(levelek) * lw + (len(levelek) - 1) * res
    lap.doboz(azon, cimke(azon, nev), 20 + teljes // 2 - 160, 20, 320, 56, stilus(18, KEK))
    lh = max(magassag(cimke(la, ln), lw, lbetu, 56) for la, ln, _, _ in levelek)
    for k, (lazon, lnev, megoldasok, hatarok) in enumerate(levelek):
        x = 20 + k * (lw + res)
        lap.doboz(lazon, cimke(lazon, lnev), x, 116, lw, lh, stilus(lbetu))
        lap.el_le(azon, lazon)
        y = 116 + lh + 24
        for j, szoveg in enumerate(megoldasok + hatarok):
            hatar = j >= len(megoldasok)
            szoveg = tord(('Határ – ' if hatar else '') + szoveg)
            h = magassag(szoveg, lw - beh, mbetu, 44)
            lap.doboz(f'{lazon}m{j}', szoveg, x + beh, y, lw - beh, h, stilus(mbetu, HATAR if hatar else MEGOLDAS))
            lap.el_oldalt(lazon, f'{lazon}m{j}', beh / 2)
            y += h + 10
    return lap


def main():
    lapok = [attekinto()] + [ag_lap(*ag) for ag in FA]
    ki = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'kovetelmenyfa.drawio')
    with open(ki, 'w', encoding='utf-8') as f:
        f.write('<mxfile host="app.diagrams.net">\n' + ''.join(l.xml() for l in lapok) + '</mxfile>\n')
    print(f'{ki}: {len(lapok)} lap – ' + ', '.join(l.nev for l in lapok))


if __name__ == '__main__':
    main()

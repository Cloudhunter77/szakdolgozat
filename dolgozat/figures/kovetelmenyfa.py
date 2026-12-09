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
         ['A meglévő alkatrészkészlet felhasználása', 'NYÁK és alkatrészek összevont rendelésben',
          'Saját beültetés gépi beültetés helyett'], []),
        ('A2', 'Csak az kerül rá, ami kell',
         ['Opcionális részek csak igény szerint beültetve', 'LED-modul: közös árammérés csatornánkénti helyett',
          'Galvanikus leválasztás csak a LED-modulon'], []),
        ('A3', 'Olcsó bővíthetőség',
         ['Későbbi bővítések helye beültetés nélkül', 'Hely LoRa-rádiónak és fogyasztásmérésnek',
          'Hely EMC-szűrőalkatrészeknek'], []),
        ('A4', 'Egyszer tervezve, sokszor felhasználva',
         ['Közös modulmag minden modulon', 'Minden lap azonos méretű', 'Egyféle ház mind a négy laphoz'], []),
    ]),
    ('B', 'Kompatibilis, gyártófüggetlen', [
        ('B1', 'Szabványos okosotthon-protokoll',
         ['A vezérlő Matter-hídként működik', 'Minden modul külön Matter-eszköz', 'Bármely Matter-képes okosotthon-szoftverrel használható'], []),
        ('B2', 'Többféle hálózat',
         ['Thread- és Wi-Fi-kapcsolat', 'Vezetékes Ethernet (opcionális)', 'LoRa távoli node-okhoz (később)'], []),
        ('B3', 'Nyitott modulbusz',
         ['CAN-busz, CANopen-alapú saját protokoll', 'Minden modul egységes regisztertáblával',
          'A protokoll nem függ a mikrokontrollertől'], []),
        ('B4', 'Szabványos terhelés és érzékelők',
         ['Bármilyen 12/24 V-os LED-szalag', 'Potenciálmentes relékimenetek', 'Szabványos kapcsoló és analóg érzékelők'], []),
    ]),
    ('C', 'Könnyen üzembe helyezhető és bővíthető', [
        ('C1', 'Modulra bontás',
         ['Minden modul egyetlen feladatot lát el', 'Bővítés újabb modul láncra fűzésével',
          'A vezérlő a lánc bármely pontján lehet'], []),
        ('C2', 'Automatikus csatlakozás',
         ['Automatikus buszcím az egyedi azonosítóból', 'A modul közli a típusát és képességeit',
          'Új modul Matter-újrapárosítás nélkül'], []),
        ('C3', 'Egy helyről karbantartható',
         ['A vezérlő hálózaton frissíthető (OTA)', 'A modulok firmware-je a buszon frissíthető',
          'Minden modul állapota egy helyről lekérdezhető'], []),
    ]),
    ('D', 'Megbízható, jó minőségű működés', [
        ('D1', 'Egy rész kiesése nem állítja le a többit',
         ['Vezérlő-kiesésnél a modul tartja az állapotát', 'Internet nélkül is működik',
          'Buszzárlat nem állítja le a vezérlőt'], []),
        ('D2', 'Azonnali reakció', ['A modul az eseményt azonnal, magától jelzi', 'Sürgős üzenet elsőbbséggel'], []),
        ('D3', 'Jó minőségű kimenet',
         ['Hallhatatlan, kamerán nem villogó PWM', 'Lépcsőmentes halványítás kis fényerőn is',
          'Bekapcsoláskor nincs felvillanás'], []),
        ('D4', 'Hibafelismerés, öndiagnosztika',
         ['Kiégett biztosíték, zárlatos FET, hiányzó szalag felismerése', 'Tápfeszültségek és hőmérséklet mérése'], []),
    ]),
    ('E', 'Biztonságos', [
        ('E1', 'Érintésvédelem',
         ['Törpefeszültségű táp (12–26 V)', '230 V csak a relémodulon, elválasztva', 'A relémodul az elosztódobozba kerül'], []),
        ('E2', 'Tűzvédelem',
         ['1. Biztosítékok a terheléshez igazítva', '2. Hardveres túláram-lekapcsolás', '3. Hőmérséklet-figyelés a firmware-ben'], []),
        ('E3', 'Biztonságos alapállapot',
         ['Bekapcsoláskor minden kimenet kikapcsolva', 'Firmware nélkül is kikapcsolva',
          'Ismeretlen modultípusnál a kimenetek tiltva'], []),
        ('E4', 'Védelem hibás bekötés ellen',
         ['Fordított polaritás elleni védelem', 'Áramkorlát a busz zárlatánál', 'A LED-modul leválasztva a buszról'], []),
    ]),
    ('F', 'Beépíthető', [
        ('F1', 'Szabványos házban, elosztószekrényben',
         ['DIN-sínes ház, 4 modulszélesség', 'A modulok rövid láncban a vezérlő mellett', 'A prototípus 3D-nyomtatott házban'], []),
        ('F2', 'Egyszerű bekötés a terepen',
         ['Felül táp és busz, alul a terepi csatlakozók', 'Sorkapcsok, érzékelőnként külön csatlakozó',
          'A busz és az érzékelők csatlakozója nem téveszthető össze'], []),
        ('F3', 'Beépítve is működik a rádió',
         ['Külső antennás rádiómodul fém szekrényhez', 'Gyenge rádiókapcsolatnál vezetékes Ethernet'], []),
        ('F4', 'Beépítve is látható az állapot',
         ['Állapot-LED-ek az előlapon, fényvezetővel', 'Csatornánkénti LED-ek a LED-modulon'], []),
    ]),
    ('G', 'Megvalósítható a határidőig', [
        ('G1', 'Kész, ismert alapokra épül',
         ['A gyártó Matter-fejlesztőkészlete kész példákkal', 'Ismert, már használt alkatrészek'], []),
        ('G2', 'Egyszerű első változat', ['Ami nem fér bele, a 2. változatba kerül', 'A hangvezérlés kimaradt'], []),
        ('G3', 'Saját kézzel gyártható és beültethető',
         ['Alkatrészek csak a felső oldalon', 'Beültetés stencillel és reflow-kemencével', 'Mérőpontok az élesztéshez'], []),
        ('G4', 'Fokozatosan bemutatható',
         ['Hardveren tesztelt mérföldkövek', '1. mérföldkő: ESPHome-os vezérlő-demó',
          '2. mérföldkő: Matter-alapú vezérlő a Home Assistantben'], []),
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
    return max(minimum, int(sor * betu * 1.2 + 12))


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
    """Az egész fa sorokba rendezve: bal felül a gyökér, alatta ágonként egy sor (ág, mellette a levelei);
    a dolgozatban \\textwidth széles, álló ábra."""
    lap = Lap('Követelményfa', 'kovetelmenyfa')
    agx, agw, lx, lw, res, betu = 50, 150, 220, 150, 10, 15
    lap.doboz('R0', GYOKER, 20, 20, 320, 44, stilus(17, 'fontStyle=1;' + KEK))
    y = 64 + 30
    for azon, nev, levelek in FA:
        lh = max(magassag(cimke(la, ln), lw, betu, 44) for la, ln, _, _ in levelek)
        sinh = y + 8                    # a levelek fölötti sín
        ly = sinh + 10
        agh = max(magassag(cimke(azon, nev), agw, betu, 44), lh)
        lap.doboz(azon, cimke(azon, nev), agx, ly, agw, agh, stilus(betu, 'fontStyle=1;'))
        lap.el_oldalt('R0', azon, 15)
        for k, (lazon, lnev, _, _) in enumerate(levelek):
            x = lx + k * (lw + res)
            lap.doboz(lazon, cimke(lazon, lnev), x, ly, lw, lh, stilus(betu))
            ex = agx + agw + (lx - agx - agw) / 2
            lap._el(azon, lazon, (1, 0.5), (0.5, 0), [(ex, ly + agh / 2), (ex, sinh), (x + lw / 2, sinh)])
        y = ly + max(agh, lh) + 14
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
        y = 116 + lh + 16
        for j, szoveg in enumerate(megoldasok + hatarok):
            hatar = j >= len(megoldasok)
            szoveg = tord(('Határ – ' if hatar else '') + szoveg)
            h = magassag(szoveg, lw - beh, mbetu, 36)
            lap.doboz(f'{lazon}m{j}', szoveg, x + beh, y, lw - beh, h, stilus(mbetu, HATAR if hatar else MEGOLDAS))
            lap.el_oldalt(lazon, f'{lazon}m{j}', beh / 2)
            y += h + 6
    return lap


def main():
    lapok = [attekinto()] + [ag_lap(*ag) for ag in FA]
    ki = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'kovetelmenyfa.drawio')
    with open(ki, 'w', encoding='utf-8') as f:
        f.write('<mxfile host="app.diagrams.net">\n' + ''.join(l.xml() for l in lapok) + '</mxfile>\n')
    print(f'{ki}: {len(lapok)} lap – ' + ', '.join(l.nev for l in lapok))


if __name__ == '__main__':
    main()

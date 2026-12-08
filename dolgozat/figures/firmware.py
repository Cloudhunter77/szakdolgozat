#!/usr/bin/env python3
"""Az 5. fejezet (firmware) ábrái (draw.io, 4 lap):
  1. retegek  – a vezérlő és a modul firmware-ének rétegei, a közös, hardverfüggetlen részek
  2. csatlakozas – egy modul csatlakozása és működése (szekvencia: modul – vezérlő – okosotthon-vezérlő)
  3. led      – a LED-modul jelútja: parancs → PWM, túláram-védelem, mérések
  4. pwm      – a hat PWM-kimenet időzítése: fázistolás és periódusvégi csatornák (D99)

Kimenet: dolgozat/figures/firmware.drawio (felülírja). Export: make abrak → figures/firmware-<lap>.pdf
Futtatás: python3 dolgozat/figures/firmware.py
Ha az ábrát draw.io-ban kézzel átszerkeszted, onnantól a .drawio a forrás – ezt ne futtasd újra (mint a D67-nél).

Betűméret: ~840 px széles lap → \\textwidth (425 pt), szorzó ~0,5 → 15 px ≈ 7,6 pt (mint a rendszer.py-ban).
"""
import os
from xml.sax.saxutils import escape

DOBOZ = 'rounded=1;whiteSpace=wrap;html=1;arcSize=10;spacingLeft=4;spacingRight=4;fontSize=15;'
KEK = 'fillColor=#dae8fc;strokeColor=#6c8ebf;'
ZOLD = 'fillColor=#d5e8d4;strokeColor=#82b366;'
SZURKE = 'fillColor=#f5f5f5;strokeColor=#999999;fontColor=#333333;'
SARGA = 'fillColor=#fff2cc;strokeColor=#d6b656;'
PIROS = 'fillColor=#f8cecc;strokeColor=#b85450;'
KERET = 'rounded=1;whiteSpace=wrap;html=1;arcSize=4;dashed=1;fillColor=none;strokeColor=#666666;verticalAlign=top;' \
        'align=left;spacingLeft=8;spacingTop=4;fontSize=15;fontStyle=1;'
SZOVEG = 'text;html=1;whiteSpace=wrap;align=center;verticalAlign=middle;fontSize=13;'
JEGYZET = 'rounded=0;whiteSpace=wrap;html=1;fontSize=13;fillColor=#ffffff;strokeColor=#999999;'
EL = 'edgeStyle=none;rounded=0;html=1;endArrow=none;exitPerimeter=0;entryPerimeter=0;fontSize=13;'
NYIL = 'endArrow=block;endFill=1;endSize=6;'
ORTO = 'edgeStyle=orthogonalEdgeStyle;'
FELIRAT = 'labelBackgroundColor=#ffffff;'


def q(s):
    return escape(s, {'"': '&quot;'})


class Lap:
    def __init__(self, nev, lid):
        self.nev, self.lid, self.cellak, self.w, self.h, self.n = nev, lid, [], 0, 0, 0

    def _meret(self, x, y):
        self.w, self.h = max(self.w, x), max(self.h, y)

    def doboz(self, cid, szoveg, x, y, w, h, stilus):
        self.cellak.append(
            f'        <mxCell id="{cid}" value="{q(szoveg)}" style="{stilus}" vertex="1" parent="1">\n'
            f'          <mxGeometry x="{x}" y="{y}" width="{w}" height="{h}" as="geometry" />\n        </mxCell>\n')
        self._meret(x + w, y + h)

    def el(self, forras, cel, ki, be, felirat='', extra=''):
        """Él két doboz között: ki/be = (x, y) arány a forrás / cél dobozán."""
        self.n += 1
        self.cellak.append(
            f'        <mxCell id="e{self.n}" value="{q(felirat)}" style="{EL}{extra}exitX={ki[0]};exitY={ki[1]};'
            f'entryX={be[0]};entryY={be[1]};" edge="1" parent="1" source="{forras}" target="{cel}">\n'
            f'          <mxGeometry relative="1" as="geometry" />\n        </mxCell>\n')

    def vonal(self, pontok, felirat='', extra=''):
        """Szabad vonal (töröttvonal) pontokon át, dobozok nélkül."""
        self.n += 1
        (x0, y0), (x1, y1), kozep = pontok[0], pontok[-1], pontok[1:-1]
        tomb = ''
        if kozep:
            tomb = '            <Array as="points">\n' + ''.join(
                f'              <mxPoint x="{x}" y="{y}" />\n' for x, y in kozep) + '            </Array>\n'
        self.cellak.append(
            f'        <mxCell id="v{self.n}" value="{q(felirat)}" style="{EL}{extra}" edge="1" parent="1">\n'
            f'          <mxGeometry relative="1" as="geometry">\n'
            f'            <mxPoint x="{x0}" y="{y0}" as="sourcePoint" />\n'
            f'            <mxPoint x="{x1}" y="{y1}" as="targetPoint" />\n{tomb}'
            f'          </mxGeometry>\n        </mxCell>\n')
        for x, y in pontok:
            self._meret(x, y)

    def xml(self):
        return (f'  <diagram id="{self.lid}" name="{escape(self.nev)}">\n'
                f'    <mxGraphModel dx="1400" dy="600" grid="1" gridSize="10" guides="1" tooltips="1" connect="1" arrows="1" '
                f'fold="1" page="1" pageScale="1" pageWidth="{self.w + 20}" pageHeight="{self.h + 20}" math="0" shadow="0">\n'
                f'      <root>\n        <mxCell id="0" />\n        <mxCell id="1" parent="0" />\n'
                + ''.join(self.cellak) + '      </root>\n    </mxGraphModel>\n  </diagram>\n')


def jelmagyarazat(L, x, y, tetelek, szel=330):
    for i, (stilus, szoveg) in enumerate(tetelek):
        L.doboz(f'jm{i}', '', x, y + 30 * i, 30, 20, DOBOZ + stilus)
        L.doboz(f'jmt{i}', szoveg, x + 40, y + 30 * i - 5, szel, 30, SZOVEG + 'align=left;')


def retegek():
    """A két firmware rétegei; zöld = hardverfüggetlen C-kód, Linuxon tesztelve, a vezérlőn és a modulon közös könyvtár."""
    L = Lap('Rétegek', 'firmware-retegek')
    L.doboz('ha', '<b>Okosotthon-vezérlő</b> (pl. Home Assistant)', 230, 20, 380, 46, DOBOZ + SZURKE)

    L.doboz('vk', 'Vezérlő', 20, 100, 390, 480, KERET)
    L.doboz('mat', '<b>Matter-híd</b><br>lámpánként egy híd-endpoint, attribútumok ↔ parancsok', 40, 140, 350, 70, DOBOZ + KEK)
    L.doboz('mag', '<b>Vezérlő-mag</b><br>modultábla, beállítások, színkeverés, helyi szabályok, utolsó állapot',
            40, 230, 350, 70, DOBOZ + ZOLD)
    L.doboz('vpr', '<b>Modul-protokoll</b> – vezérlő oldal<br>címkiosztás, heartbeat, regiszterek', 40, 320, 350, 70,
            DOBOZ + ZOLD)
    L.doboz('vhw', '<b>Hardverréteg</b><br>CAN (saját adási sor), V_BUS, állapot-LED', 40, 410, 350, 70, DOBOZ + SARGA)
    L.doboz('sim', '<b>Virtuális LED-modul</b> (teszthez): a modul magja a vezérlőn, belső buszon', 70, 500, 320, 60,
            DOBOZ + ZOLD + 'dashed=1;')

    L.doboz('mk', 'Modul (pl. LED-modul)', 450, 100, 390, 400, KERET)
    L.doboz('app', '<b>Modul-alkalmazás</b><br>regisztertábla, parancs → csatornák, állapot- és mérésjelentés',
            470, 140, 350, 70, DOBOZ + ZOLD)
    L.doboz('mpr', '<b>Modul-protokoll</b> – modul oldal<br><br>HELLO → cím, heartbeat, regiszterek, PDO',
            470, 230, 170, 160, DOBOZ + ZOLD)
    L.doboz('mot', '<b>Fénymotor</b><br><br>átmenet, érzeti skála → kitöltés, áramkorlát, önteszt',
            650, 230, 170, 160, DOBOZ + ZOLD)
    L.doboz('mhw', '<b>Hardverréteg</b><br>CAN, PWM + DMA, túláram-védelem, mérések, watchdog', 470, 410, 350, 70,
            DOBOZ + SARGA)

    L.el('ha', 'mat', (0.289, 1), (0.857, 0), 'Matter', FELIRAT)
    for a, b in [('mat', 'mag'), ('mag', 'vpr'), ('vpr', 'vhw')]:
        L.el(a, b, (0.5, 1), (0.5, 0))
    L.el('app', 'mpr', (0.243, 1), (0.5, 0))
    L.el('app', 'mot', (0.757, 1), (0.5, 0))
    L.el('mpr', 'mhw', (0.5, 1), (0.243, 0))
    L.el('mot', 'mhw', (0.5, 1), (0.757, 0))
    L.el('vhw', 'mhw', (1, 0.5), (0, 0.5), 'CAN-busz', FELIRAT + 'startArrow=block;startFill=1;endArrow=block;endFill=1;')
    L.vonal([(70, 530), (30, 530), (30, 355), (40, 355)], '',
            'dashed=1;startArrow=block;startFill=1;endArrow=block;endFill=1;endSize=6;startSize=6;')

    jelmagyarazat(L, 470, 530, [(KEK, 'Matter-keretrendszerre épül'),
                                (ZOLD, 'hardverfüggetlen C-kód, Linuxon tesztelve'),
                                (SARGA, 'hardverfüggő réteg')])
    return L


def csatlakozas():
    """Szekvencia: címkiosztás (HELLO/ASSIGN) → beállítás (D128) → működés (parancs, visszajelzés, heartbeat)."""
    L = Lap('Csatlakozás', 'firmware-csatlakozas')
    X = {'m': 150, 'v': 470, 'h': 750}
    nevek = {'m': '<b>Modul</b>', 'v': '<b>Vezérlő</b>', 'h': '<b>Okosotthon-vezérlő</b>'}
    for k, x in X.items():
        L.doboz('fej' + k, nevek[k], x - 95, 20, 190, 40, DOBOZ + (SZURKE if k == 'h' else ZOLD))
    VEGE = 850
    for k, x in X.items():
        L.vonal([(x, 60), (x, VEGE)], extra='dashed=1;strokeColor=#999999;')

    def uzenet(a, b, y, szoveg, valasz=False, ketiranyu=False):
        stilus = NYIL + 'verticalAlign=bottom;labelBackgroundColor=none;'
        if valasz:
            stilus += 'dashed=1;'
        if ketiranyu:
            stilus += 'startArrow=block;startFill=1;'
        L.vonal([(X[a], y), (X[b], y)], szoveg, stilus)

    def jegyzet(k, y, szoveg, w=230, h=34):
        L.n += 1
        L.doboz(f'j{L.n}', szoveg, X[k] - w / 2, y, w, h, JEGYZET)

    def szakasz(y, szoveg):
        L.vonal([(20, y), (840, y)], extra='strokeColor=#666666;dashed=1;dashPattern=8 4;')
        L.n += 1
        L.doboz(f's{L.n}', f'<b>{szoveg}</b>', 20, y + 2, 200, 24, SZOVEG + 'align=left;fontSize=14;')

    szakasz(75, '1. Címkiosztás')
    jegyzet('m', 105, 'bekapcsolás: minden kimenet KI')
    uzenet('m', 'v', 175, 'HELLO (UID-hash, típus) – 1 s-onként')
    jegyzet('v', 185, 'UID → node-ID (tárolva); új modulnak a legkisebb szabad')
    uzenet('v', 'm', 255, 'ASSIGN (node-ID)')
    uzenet('m', 'v', 290, 'heartbeat (állapot, hibabitek)')
    uzenet('v', 'h', 290, 'új modulnál: új endpointok', valasz=True)

    szakasz(315, '2. Beállítás')
    uzenet('v', 'm', 365, 'regiszterírások: csoportok, korlátok…')
    uzenet('m', 'v', 395, 'nyugták', valasz=True)
    uzenet('v', 'm', 435, 'beállítás kész (LED_CONFIGURED = 1)')
    jegyzet('m', 445, 'a kimenetek engedélyezve')
    uzenet('v', 'm', 510, 'RPDO1: a lámpák utolsó állapota')

    szakasz(535, '3. Működés')
    uzenet('h', 'v', 585, 'parancs (be/ki, fényerő, szín)')
    jegyzet('v', 595, 'színkeverés → csatornaértékek')
    uzenet('v', 'm', 665, 'RPDO1: csatornaértékek + átmenet')
    jegyzet('m', 675, 'átmenet, PWM')
    uzenet('m', 'v', 745, 'TPDO1: csatornaállapot (változáskor)')
    uzenet('v', 'h', 745, 'attribútum-jelentés', valasz=True)
    uzenet('m', 'v', 785, 'TPDO2: mérések (5 s / 60 s)')
    uzenet('m', 'v', 830, 'heartbeat, 1 s (3 s csend = kiesett)', ketiranyu=True)
    return L


def led():
    """A LED-modul jelútja: szoftver → perifériák → teljesítményfokozat; túláram-ág és mérések."""
    L = Lap('LED-modul', 'firmware-led')
    L.doboz('ksz', 'Szoftver', 20, 20, 250, 610, KERET)
    L.doboz('kpe', 'Perifériák (szoftver nélkül futnak)', 300, 20, 260, 610, KERET)
    L.doboz('kte', 'Teljesítményfokozat', 590, 20, 250, 610, KERET)

    L.doboz('app', '<b>Modul-alkalmazás</b><br>parancs (RPDO1), beállítás', 40, 60, 210, 60, DOBOZ + ZOLD)
    L.doboz('mot', '<b>Fénymotor</b> (1 ms-onként)<br>átmenet, érzeti skála, áramkorlát', 40, 150, 210, 70, DOBOZ + ZOLD)
    L.doboz('fil', '<b>Félpuffer kitöltése</b><br>DMA-megszakításra, 25 periódus', 40, 250, 210, 60, DOBOZ + SARGA)
    L.doboz('brk', '<b>Lekapcsolás kezelése</b><br>(megszakítás) EMCY, hibaállapot; vissza új paranccsal', 40, 365, 210, 90,
            DOBOZ + SARGA)
    L.doboz('mer', '<b>Mérések, diagnosztika</b><br>átlag → TPDO2; drain → szalag, biztosíték, FET → TPDO1',
            40, 520, 210, 90, DOBOZ + ZOLD)

    L.doboz('dma', '<b>DMA</b> (körkörös)<br>periódusonként új kitöltés', 320, 250, 160, 60, DOBOZ + SARGA)
    L.doboz('tim', '<b>Időzítők</b> (3 db, 25 kHz)<br>fázistolva, 6 PWM-kimenet', 320, 150, 220, 70, DOBOZ + SARGA)
    L.doboz('kom', '<b>Komparátor</b>', 320, 370, 220, 50, DOBOZ + PIROS)
    L.doboz('dac', '<b>DAC</b>: küszöb a beállításból', 320, 450, 220, 40, DOBOZ + SARGA)
    L.doboz('adc', '<b>ADC</b> (körkörös DMA)<br>áram, feszültségek, drain-ek, hőmérséklet', 320, 520, 220, 90,
            DOBOZ + SARGA)

    L.doboz('fet', '<b>Kapumeghajtók, FET-ek</b>', 610, 150, 210, 70, DOBOZ + SZURKE)
    L.doboz('led', '<b>LED-szalagok</b>', 610, 250, 210, 60, DOBOZ + SZURKE)
    L.doboz('son', '<b>Söntellenállás + erősítő</b><br>össz-áram', 610, 380, 210, 60, DOBOZ + SZURKE)

    a = FELIRAT + NYIL
    L.el('app', 'mot', (0.5, 1), (0.5, 0), '', a)
    L.el('mot', 'fil', (0.5, 1), (0.5, 0), '', a)
    L.el('fil', 'dma', (1, 0.5), (0, 0.5), '', a)
    L.el('dma', 'tim', (0.5, 0), (0.364, 1), '', a)
    L.el('tim', 'fet', (1, 0.5), (0, 0.5), '', a)
    L.el('fet', 'led', (0.5, 1), (0.5, 0), '', a)
    L.el('led', 'son', (0.5, 1), (0.5, 0), '', a)
    L.el('son', 'kom', (0, 0.333), (1, 0.5), '', a)
    L.el('dac', 'kom', (0.5, 0), (0.5, 1), '', a)
    L.el('kom', 'tim', (0.864, 0), (0.864, 1), 'break:<br>azonnal KI', a + 'strokeColor=#b85450;fontColor=#b85450;')
    L.el('kom', 'brk', (0, 0.5), (1, 0.357), '', a + 'strokeColor=#b85450;fontColor=#b85450;')
    L.el('son', 'adc', (0.5, 1), (1, 0.4), '', a + ORTO)
    L.el('fet', 'adc', (1, 0.5), (1, 0.7), 'drain', a + ORTO)
    L.el('adc', 'mer', (0, 0.5), (1, 0.5), '', a)
    jelmagyarazat(L, 30, 650, [(ZOLD, 'hardverfüggetlen C-kód, Linuxon tesztelve (a virtuális modulban is ez fut)'),
                               (SARGA, 'hardverfüggő kód, illetve a mikrovezérlő perifériái'),
                               (PIROS, 'túláram-védelem: hardveres lekapcsolás, szoftver nélkül')], 520)
    return L


def pwm():
    """Hat PWM-kimenet két perióduson: három időzítő T/3-mal eltolva, a CH2 és a CH5 a periódus végén kapcsol (D99)."""
    L = Lap('PWM', 'firmware-pwm')
    X0, P, Y0, SOR, MAG = 200, 320, 50, 52, 30   # P = egy periódus px-ben; két periódus látszik
    d = 0.3                                       # kitöltés a rajzon
    csat = [('CH1', '1. időzítő', 0, False), ('CH2', '1. időzítő, végén', 0, True), ('CH3', '1. időzítő', 0, False),
            ('CH4', '2. időzítő, +T/3', 1 / 3, False), ('CH5', '2. időzítő, +T/3, végén', 1 / 3, True),
            ('CH6', '3. időzítő, +2T/3', 2 / 3, False)]
    alja = Y0 + SOR * len(csat)
    for i in range(7):                            # rácsvonalak T/3-onként
        x = X0 + P * i / 3
        L.vonal([(x, Y0 - 10), (x, alja)], extra='dashed=1;strokeColor=#bbbbbb;')
        cimke = ['0', 'T/3', '2T/3', 'T', '4T/3', '5T/3', '2T'][i]
        L.doboz(f'r{i}', cimke, x - 30, 15, 60, 20, SZOVEG)
    for s, (nev, leiras, fazis, vegen) in enumerate(csat):
        yh, yl = Y0 + SOR * s + 8, Y0 + SOR * s + 8 + MAG
        L.doboz(f'c{s}', f'<b>{nev}</b> – {leiras}', 0, yh - 4, X0 - 10, MAG + 8,
                SZOVEG + 'align=right;fontSize=13;')
        # magas szakaszok a [0, 2] periódusablakban
        szak = []
        for k in range(-1, 3):
            a = k + fazis + (1 - d if vegen else 0)
            szak.append((max(a, 0), min(a + d, 2)))
        szak = [(a, b) for a, b in szak if b > a]
        pontok, t = [(X0, yl)], 0
        for a, b in szak:
            if a > t:
                pontok.append((X0 + P * a, yl))
            if a == 0:
                pontok[0] = (X0, yh)
            else:
                pontok.append((X0 + P * a, yh))
            if b < 2:
                pontok += [(X0 + P * b, yh), (X0 + P * b, yl)]
            else:
                pontok.append((X0 + P * 2, yh))
            t = b
        if pontok[-1][0] < X0 + 2 * P:
            pontok.append((X0 + 2 * P, yl))
        pontok = [(round(x, 1), y) for x, y in pontok]
        L.vonal(pontok, extra='strokeWidth=2;strokeColor=#1f4e79;')
    return L


def feladatok():
    """A vezérlő párhuzamos feladatai: Matter-szál, konzol, HA-figyelő → parancssor → busz-feladat → adási sor → adó-feladat."""
    L = Lap('Feladatok', 'firmware-feladatok')
    a = FELIRAT + NYIL
    L.doboz('mat', '<b>Matter-szál</b><br>attribútum változott', 20, 40, 220, 70, DOBOZ + KEK)
    L.doboz('kon', '<b>Konzol</b> (USB)', 20, 150, 220, 50, DOBOZ + SZURKE)
    L.doboz('haw', '<b>HA-figyelő</b><br>elérhető-e az okosotthon-vezérlő', 20, 240, 220, 60, DOBOZ + SZURKE)
    L.doboz('psor', 'parancssor', 290, 145, 110, 60, DOBOZ + SARGA + 'shape=process;size=0.12;')
    L.doboz('busz', '<b>Busz-feladat</b><br>10 ms-onként<br><br>vezérlő-mag<br>modul-protokoll<br>virtuális modulok',
            450, 40, 200, 260, DOBOZ + ZOLD)
    L.doboz('asor', 'adási sor', 700, 40, 130, 50, DOBOZ + SARGA + 'shape=process;size=0.12;')
    L.doboz('ado', '<b>Adó-feladat</b><br>legmagasabb prioritás', 700, 130, 130, 70, DOBOZ + SARGA)
    L.doboz('twai', '<b>CAN-vezérlő</b><br>egyszerre 1 keret', 700, 240, 130, 60, DOBOZ + SZURKE)
    L.doboz('can', 'CAN-busz', 700, 350, 130, 40, DOBOZ + SZURKE)
    L.doboz('vsor', 'vételi sor', 475, 345, 150, 50, DOBOZ + SARGA + 'shape=process;size=0.08;')

    L.el('busz', 'mat', (0, 0.135), (1, 0.5), 'események<br>(zárral)', a)
    L.el('mat', 'psor', (1, 0.85), (0.5, 0), '', a + ORTO)
    L.el('kon', 'psor', (1, 0.5), (0, 0.333), '', a)
    L.el('haw', 'psor', (1, 0.5), (0.5, 1), '', a + ORTO)
    L.el('psor', 'busz', (1, 0.5), (0, 0.673), '', a)
    L.el('busz', 'asor', (1, 0.096), (0, 0.5), '', a)
    L.el('asor', 'ado', (0.3, 1), (0.3, 0), '', a)
    L.el('ado', 'twai', (0.3, 1), (0.3, 0), '', a)
    L.el('twai', 'ado', (0.75, 0), (0.75, 1), 'kész', a + 'dashed=1;')
    L.el('twai', 'can', (0.5, 1), (0.5, 0), '', a + 'startArrow=block;startFill=1;')
    L.el('twai', 'vsor', (0, 0.8), (1, 0.5), 'megszakítás', a + ORTO)
    L.el('vsor', 'busz', (0.5, 0), (0.5, 1), '', a)
    return L


def allapotok():
    """Egy modul állapotai a modul és a vezérlő szemszögéből (mp_node, mp_master)."""
    L = Lap('Állapotok', 'firmware-allapotok')
    a = FELIRAT + NYIL + 'fontSize=12;'
    AL = DOBOZ + 'arcSize=30;'
    L.doboz('km', 'A modulon', 20, 20, 390, 470, KERET)
    L.doboz('m0', '<b>Nincs cím</b><br>HELLO 1 s-onként, kimenetek KI', 80, 70, 270, 60, AL + ZOLD)
    L.doboz('m1', '<b>Működik</b><br>heartbeat; kimenetek a beállítás után', 80, 210, 270, 60, AL + ZOLD)
    L.doboz('m2', '<b>Hiba</b><br>kimenetek KI (pl. túláram)', 40, 360, 160, 60, AL + PIROS)
    L.doboz('m3', '<b>Bootloader</b><br>firmware-frissítés', 230, 360, 160, 60, AL + SZURKE + 'dashed=1;')
    L.vonal([(215, 45), (215, 70)], 'bekapcsolás', a + 'labelPosition=right;align=left;spacingLeft=6;')
    L.el('m0', 'm1', (0.35, 1), (0.35, 0), 'ASSIGN (cím)', a)
    L.el('m1', 'm0', (0.65, 0), (0.65, 1), 'újracímzés', a)
    L.el('m1', 'm2', (0.2, 1), (0.6, 0), 'hiba', a)
    L.el('m2', 'm1', (0.85, 0), (0.42, 1), 'új parancs', a)
    L.el('m1', 'm3', (0.8, 1), (0.5, 0), 'NMT', a + 'dashed=1;')
    L.doboz('mj', 'vezérlő-heartbeat nélkül is: cím és kimenetek maradnak', 40, 440, 350, 36, SZOVEG + 'fontSize=12;')

    L.doboz('kv', 'A vezérlőn (modulonként)', 450, 20, 390, 470, KERET)
    L.doboz('a0', '<b>Ismeretlen</b>', 560, 60, 170, 44, AL + SZURKE)
    L.doboz('a1', '<b>Címet kapott</b><br>ismert UID: a tárolt cím', 520, 160, 250, 56, AL + ZOLD)
    L.doboz('a2', '<b>Elérhető</b><br>beállítás + utolsó állapot leküldve', 520, 280, 250, 56, AL + ZOLD)
    L.doboz('a3', '<b>Nem elérhető</b><br>a Matterben: Reachable = hamis', 520, 400, 250, 56, AL + PIROS)
    L.el('a0', 'a1', (0.5, 1), (0.5, 0), 'HELLO (új UID: új endpointok)', a)
    L.el('a1', 'a2', (0.5, 1), (0.5, 0), 'első heartbeat', a)
    L.el('a2', 'a3', (0.3, 1), (0.3, 0), '3 s heartbeat nélkül', a)
    L.el('a3', 'a2', (0.7, 0), (0.7, 1), 'heartbeat', a)
    L.vonal([(770, 308), (815, 308), (815, 188), (770, 188)], 'HELLO<br>(újraindult)',
            a + 'labelPosition=right;align=left;')
    return L


def matter():
    """A LED-modul beállításából Matter-endpointok: csatorna-csoportok → híd-endpointok az Aggregator alatt (D135)."""
    L = Lap('Matter-modell', 'firmware-matter')
    a = FELIRAT + NYIL
    L.doboz('kl', 'LED-modul', 20, 20, 250, 440, KERET)
    cs = [('CH1', 'meleg fehér'), ('CH2', 'hideg fehér'), ('CH3', 'piros'), ('CH4', 'zöld'), ('CH5', 'kék'),
          ('CH6', 'egyszínű')]
    szinek = [SARGA, SARGA, PIROS, ZOLD, KEK, SZURKE]
    for i, ((n, s), sz) in enumerate(zip(cs, szinek)):
        L.doboz(f'ch{i}', f'<b>{n}</b> – {s}', 40, 60 + 62 * i + (14 if i >= 2 else 0) + (14 if i >= 5 else 0), 150, 44,
                DOBOZ + sz + 'fontSize=14;')
    # csoportkeretek
    ZAR = 'shape=curlyBracket;rounded=1;flipH=1;html=1;strokeWidth=1.5;strokeColor=#666666;size=0.5;'
    L.doboz('g1', '', 200, 60, 24, 106, ZAR)
    L.doboz('g2', '', 200, 136 + 50, 24, 168, ZAR)
    L.doboz('g3', '', 200, 382, 24, 44, ZAR)
    L.doboz('cfg', 'beállítás (a vezérlőn tárolva):<br><code>cct:1-2@3000/6000 rgb:3-5 mono:6</code>', 20, 470, 400, 44,
            SZOVEG + 'align=left;')

    L.doboz('kn', 'Matter-node (a vezérlő)', 320, 20, 520, 440, KERET)
    L.doboz('ep0', '<b>0 – gyökér</b>: hálózat, párosítás, a node adatai', 340, 55, 480, 40, DOBOZ + KEK)
    L.doboz('ep1', '<b>1 – gyűjtő</b> (<i>Aggregator</i>): a híd-endpointok listája', 340, 110, 480, 40, DOBOZ + KEK)
    lampak = [('11 – színhőmérséklet-lámpa', '<i>Color Temperature Light</i>: be/ki, fényerő, színhőmérséklet (3000–6000 K)'),
              ('12 – színes lámpa', '<i>Extended Color Light</i>: be/ki, fényerő, szín (HS, XY), színhőmérséklet'),
              ('13 – szabályozható lámpa', '<i>Dimmable Light</i>: be/ki, fényerő')]
    ys = [180, 270, 360]
    for i, ((cim, le), y) in enumerate(zip(lampak, ys)):
        L.doboz(f'l{i}', f'<b>{cim}</b><br>{le}', 380, y, 440, 70, DOBOZ + ZOLD + 'fontSize=14;')
        L.vonal([(360, 150), (360, y + 35), (380, y + 35)], '', 'endArrow=none;')
    L.el('g1', 'l0', (0, 0.5), (0, 0.5), '', a)
    L.el('g2', 'l1', (0, 0.5), (0, 0.5), '', a)
    L.el('g3', 'l2', (0, 0.5), (0, 0.5), '', a)
    L.doboz('nv', 'minden lámpa-endpointon: név, gyártó, <i>Reachable</i> (elérhető-e a modul); '
            'endpoint ↔ (modul UID-ja, fajta, sorszám) tárolva → újraindítás után ugyanaz a szám',
            430, 466, 410, 56, SZOVEG + 'align=left;fontSize=12;')
    return L


def fenymotor():
    """A fénymotor lépései parancstól a CCR-ig, mellette az érzeti skála (CIE L*) görbéje."""
    L = Lap('Fénymotor', 'firmware-fenymotor')
    a = FELIRAT + NYIL
    lepesek = [
        ('<b>Parancs</b>: érzeti érték 0–65 535 + átmenet ideje', ZOLD),
        ('<b>Átmenet</b> 1 ms-onként, egyenletes az érzeti skálán', ZOLD),
        ('<b>Érzeti → lineáris fény</b> (CIE L*-görbe)', ZOLD),
        ('<b>Áramkorlát</b>: közös szorzó ≤ 1 (össz-áram, blokkbiztosíték 75 %-a)', ZOLD),
        ('<b>Kitöltés</b> 1/256 lépés finomsággal + a csatorna holtideje', ZOLD),
        ('<b>Szétosztás</b> a periódusokra: pl. 2,25 lépés → 2, 2, 2, 3', ZOLD),
        ('<b>DMA → időzítő</b>: 25 periódusonként új félpuffer', SARGA),
    ]
    for i, (sz, st) in enumerate(lepesek):
        L.doboz(f'f{i}', sz, 20, 20 + 74 * i, 300, 56, DOBOZ + st + 'fontSize=14;')
        if i:
            L.el(f'f{i - 1}', f'f{i}', (0.5, 1), (0.5, 0), '', a)

    # görbe
    X0, Y0, W, H = 430, 470, 380, 380   # Y0 = az x-tengely
    L.vonal([(X0, Y0), (X0 + W + 10, Y0)], '', 'endArrow=block;endFill=1;')
    L.vonal([(X0, Y0), (X0, Y0 - H - 10)], '', 'endArrow=block;endFill=1;')
    for i in range(5):
        f = i / 4
        L.vonal([(X0 + W * f, Y0), (X0 + W * f, Y0 - H)], '', 'dashed=1;strokeColor=#dddddd;')
        L.vonal([(X0, Y0 - H * f), (X0 + W, Y0 - H * f)], '', 'dashed=1;strokeColor=#dddddd;')
        L.doboz(f'tx{i}', f'{int(f * 100)} %', X0 + W * f - 25, Y0 + 4, 50, 20, SZOVEG + 'fontSize=12;')
        L.doboz(f'ty{i}', f'{int(f * 100)} %', X0 - 52, Y0 - H * f - 10, 46, 20, SZOVEG + 'fontSize=12;align=right;')
    L.doboz('xl', 'érzeti érték (Matter-fényerő)', X0, Y0 + 24, W, 22, SZOVEG + 'fontSize=13;')
    L.doboz('yl', 'fény (kitöltés)', X0 - 100, Y0 - H / 2 - 60, 22, 120, SZOVEG + 'fontSize=13;horizontal=0;')

    def feny(p):
        Lp = 100 * p
        return Lp / 903.3 if Lp <= 8 else ((Lp + 16) / 116) ** 3

    pts = [(round(X0 + W * k / 50, 1), round(Y0 - H * feny(k / 50), 1)) for k in range(51)]
    L.vonal(pts, '', 'strokeWidth=2.5;strokeColor=#1f4e79;')
    L.vonal([(X0, Y0), (X0 + W, Y0 - H)], '', 'dashed=1;strokeColor=#999999;')
    L.doboz('lin', 'lineáris', X0 + W * 0.52, Y0 - H * 0.66, 70, 20, SZOVEG + 'fontSize=12;fontColor=#777777;')
    for p in (0.1, 0.5):
        x, y = X0 + W * p, Y0 - H * feny(p)
        L.doboz(f'pt{p}', '', x - 4, y - 4, 8, 8, 'ellipse;fillColor=#1f4e79;strokeColor=none;')
        L.doboz(f'ptt{p}', f'{int(p * 100)} % → {feny(p) * 100:.1f} %'.replace('.', ','), x - 10, y - 32, 120, 20,
                SZOVEG + 'fontSize=12;align=left;')
    return L


def flash():
    """A vezérlő 8 MB-os flash-kiosztása (D137), alatta az első 128 KB nagyítva."""
    L = Lap('Flash', 'firmware-flash')
    X, S, Y, H = 20, 100.0, 50, 60     # S = px / MB
    MB = 1 << 20

    def x(off):
        return round(X + S * off / MB, 1)

    L.doboz('fr', '', X, Y, x(0x20000) - X, H, DOBOZ + SZURKE + 'rounded=0;')
    L.doboz('fo0', '<b>1. alkalmazás</b> (3 MB)', x(0x20000), Y, x(0x320000) - x(0x20000), H, DOBOZ + KEK + 'rounded=0;')
    L.doboz('fo1', '<b>2. alkalmazás</b> (3 MB)<br>frissítéskor ide íródik', x(0x320000), Y, 300, H,
            DOBOZ + KEK + 'rounded=0;')
    L.doboz('fmf', '<b>modulok<br>firmware-képei</b><br>1,75 MB', x(0x620000), Y, x(0x7E0000) - x(0x620000), H,
            DOBOZ + ZOLD + 'rounded=0;')
    L.doboz('ffc', '', x(0x7E0000), Y, x(0x7E6000) - x(0x7E0000), H, DOBOZ + SZURKE + 'rounded=0;')
    L.doboz('fsz', '', x(0x7E6000), Y, x(0x800000) - x(0x7E6000), H, 'rounded=0;fillColor=#ffffff;strokeColor=#999999;')
    for off, cim in [(0, '0'), (0x320000, '3,1 MB'), (0x620000, '6,1 MB'), (0x800000, '8 MB')]:
        L.doboz(f'o{off}', cim, x(off) - 30, Y - 24, 60, 20, SZOVEG + 'fontSize=12;')
    L.doboz('gy', 'gyári adatok', x(0x7E0000) - 100, Y + H + 4, 100, 20, SZOVEG + 'fontSize=12;align=right;')
    L.vonal([(x(0x7E3000), Y + H), (x(0x7E3000), Y + H + 14), (x(0x7E0000) - 2, Y + H + 14)], '', 'endArrow=none;')

    # nagyítás: az első 128 KB
    Y2, H2, KB = 200, 120, 800 / 128
    L.vonal([(X, Y + H), (X, Y2)], '', 'dashed=1;strokeColor=#999999;')
    L.vonal([(x(0x20000), Y + H), (X + 800, Y2)], '', 'dashed=1;strokeColor=#999999;')
    reszek = [(0, 48, '<b>bootloader</b>', SZURKE, False), (48, 4, 'partíciós tábla', SZURKE, True),
              (52, 8, 'tanúsítvány', SZURKE, True), (60, 4, '', 'fillColor=#ffffff;strokeColor=#999999;', False),
              (64, 48, '<b>NVS</b><br>beállítások, szabályok, párosítás, UID → cím, endpoint-számok', ZOLD, False),
              (112, 4, 'NVS-kulcsok', SZURKE, True), (116, 8, 'OTA-állapot', SZURKE, True), (124, 4, 'rádió', SZURKE, True)]
    for i, (k, n, sz, st, all_) in enumerate(reszek):
        L.doboz(f'z{i}', sz, round(X + k * KB, 1), Y2, round(n * KB, 1), H2,
                DOBOZ + st + 'rounded=0;fontSize=12;' + ('horizontal=0;spacingLeft=0;spacingRight=0;' if all_ else ''))
    for k, cim in [(0, '0'), (48, '48 KB'), (64, '64 KB'), (128, '128 KB')]:
        L.doboz(f'zo{k}', cim, round(X + k * KB - 30, 1), Y2 + H2 + 4, 60, 20, SZOVEG + 'fontSize=12;')
    return L


def main():
    lapok = [retegek(), csatlakozas(), led(), pwm(), feladatok(), allapotok(), matter(), fenymotor(), flash()]
    ki = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'firmware.drawio')
    with open(ki, 'w', encoding='utf-8') as f:
        f.write('<mxfile host="app.diagrams.net">\n' + ''.join(l.xml() for l in lapok) + '</mxfile>\n')
    print(f'{ki}: {len(lapok)} lap')


if __name__ == '__main__':
    main()

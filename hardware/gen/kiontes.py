#!/usr/bin/env python3
"""A B.Cu teljes kiöntése (D110) – flatpakos python. Használat: kiontes.py <be> <ki>

- „kiontes_B_GND”: GND az egész lapon (a lap körvonala), a legalacsonyabb prioritással;
- „kiontes_B_GND_BUS”: /GND_BUS a busz-oldali sarokban – az In1-en lévő GND_BUS-zóna körvonalával (D94/D95: a 0,8 mm-es
  leválasztást a .kicad_dru szabálya adja);
- a meglévő zónák prioritása eggyel nő (a sorrendjük nem változik), így az új GND-kiöntés mindennek utat enged.
Saját rés 0,8 mm: a fedetlen (D82) +24 V-os és drain-sávok mellett ennyi maszk marad, hogy az ón ne hidaljon át.
A padok és a viák tömören (a csatlakozótüskék hőcsapdája a szűk helyeken elszigetelt szigetre jutott). Újrafuttatva a régi „kiontes_*” zónákat előbb törli.
A kitöltést a kicad-cli DRC --refill-zones --save-board csinálja meg.
"""
import sys

import pcbnew

be, ki = sys.argv[1], sys.argv[2]
b = pcbnew.LoadBoard(be)
FM = pcbnew.FromMM

regi = [z for z in b.Zones() if z.GetZoneName().startswith('kiontes_')]
for z in b.Zones():
    if not z.IsTeardropArea() and not z.GetZoneName().startswith('kiontes_'):
        z.SetAssignedPriority(z.GetAssignedPriority() + (0 if regi else 1))
for z in regi:
    b.Remove(z)


def uj(nev, net, prio, korvonal):
    z = pcbnew.ZONE(b)
    z.SetLayer(pcbnew.B_Cu)
    z.SetNetCode(b.GetNetcodeFromNetname(net))
    z.SetZoneName(nev)
    z.SetAssignedPriority(prio)
    z.SetLocalClearance(FM(0.8))
    z.SetMinThickness(FM(0.25))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
    z.SetThermalReliefGap(FM(0.5))
    z.SetThermalReliefSpokeWidth(FM(0.5))
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    z.SetIsFilled(False)
    z.Outline().RemoveAllContours()
    z.Outline().NewOutline()
    for p in korvonal:
        z.Outline().Append(p.x, p.y)
    b.Add(z)
    return z


bb = b.GetBoardEdgesBoundingBox()
lap = [pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop()), pcbnew.VECTOR2I(bb.GetRight(), bb.GetTop()),
       pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()), pcbnew.VECTOR2I(bb.GetLeft(), bb.GetBottom())]
uj('kiontes_B_GND', 'GND', 0, lap)
busz = [z for z in b.Zones() if z.GetZoneName() == 'GND_BUS_In1'][0]
o = busz.Outline().Outline(0)
uj('kiontes_B_GND_BUS', '/GND_BUS', busz.GetAssignedPriority(), [o.CPoint(i) for i in range(o.PointCount())])
pcbnew.SaveBoard(ki, b)
print('B.Cu kiöntés: GND (prio 0) + GND_BUS (prio %d), a többi zóna +1' % busz.GetAssignedPriority())

#!/usr/bin/env python3
"""Egy közös stencil mind a négy laphoz (D107): a négy NYÁK footprintjei (padjai) és körvonala egymás mellé egy
új táblára → a kicad-cli ebből F.Paste + Edge.Cuts Gerbert ír (out/gyartas/kozos-stencil-<dátum>.zip).

A JLC 380 × 280 mm-es keret nélküli stencilje (hasznos terület 360 × 200 mm) – a négy 68 × 86,5 mm-es lap
10 mm-es közzel egy sorban 302 × 86,5 mm. Flatpakos pythonnal futtatni.
"""
import os
import sys

import pcbnew

H = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
LAPOK = ['vezerlo', 'led-modul', 'rele-modul', 'bemeneti-modul']
GAP, W = 10.0, 68.0
dst = sys.argv[1]
out = pcbnew.BOARD()
out.SetCopperLayerCount(4)
FM = pcbnew.FromMM
for i, lap in enumerate(LAPOK):
    b = pcbnew.LoadBoard(os.path.join(H, lap, lap + '.kicad_pcb'))
    if i == 0:
        out.SetDesignSettings(b.GetDesignSettings())        # a paszta-rés beállítások
    d = pcbnew.VECTOR2I(FM(i * (W + GAP)), 0)
    for f in b.GetFootprints():
        if f.IsDNP() or f.IsExcludedFromBOM() and not any(p.IsOnLayer(pcbnew.F_Paste) for p in f.Pads()):
            continue
        g = pcbnew.FOOTPRINT(f)
        g.SetReference('%s_%s' % (lap[:3].upper(), f.GetReference()))
        for p in g.Pads():
            p.SetNetCode(0)
        out.Add(g)
        g.Move(d)
    bb = b.GetBoardEdgesBoundingBox()                      # a lap körvonala (téglalap) eltolva
    r = pcbnew.PCB_SHAPE(out)
    r.SetShape(pcbnew.SHAPE_T_RECT)
    r.SetLayer(pcbnew.Edge_Cuts)
    r.SetWidth(FM(0.1))
    r.SetStart(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop()) + d)
    r.SetEnd(pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()) + d)
    out.Add(r)
out.Save(dst)
print('ok', dst)

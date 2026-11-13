#!/usr/bin/env python3
"""Footprint-csere a NYÁK-on, helyben (KiCad pcbnew – a flatpakos pythonnal futtatni).

A régi footprint helyét, forgatását, hivatkozását, értékét, sémabeli útvonalát (path), egyéni mezőit és a
padok hálózatait (padszám szerint) átveszi; a hivatkozás- és értékmező helyzetét is. A rajzon (.kicad_sch) a
Footprint mezőt külön kell átírni (gen/schfp.py).

Használat: fpswap.py <be.kicad_pcb> <ki.kicad_pcb> '<json>'
  json: {"REF": "Könyvtár:Footprint", ...}   – a könyvtár a KiCad-os vagy a saját „modularis”
"""
import json
import os
import sys

import pcbnew

KICAD_LIB = '/app/extensions/Library/Footprints/footprints/'
OWN = {'modularis': os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'lib', 'modularis.pretty')}
SKIP = ('Reference', 'Value', 'Footprint', 'Datasheet', 'Description')


def load(libfp):
    lib, name = libfp.split(':', 1)
    path = OWN.get(lib, KICAD_LIB + lib + '.pretty')
    fp = pcbnew.FootprintLoad(path, name)
    if fp is None:
        raise SystemExit('nincs ilyen footprint: ' + libfp)
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp


def swap(board, ref, libfp):
    old = board.FindFootprintByReference(ref)
    new = load(libfp)
    new.SetPosition(old.GetPosition())
    new.SetOrientation(old.GetOrientation())
    if old.IsFlipped() != new.IsFlipped():
        new.Flip(new.GetPosition(), pcbnew.FLIP_DIRECTION_TOP_BOTTOM)
    new.SetReference(old.GetReference())
    new.SetValue(old.GetValue())
    new.SetPath(old.GetPath())
    new.SetLocked(old.IsLocked())
    try:
        new.SetSheetname(old.GetSheetname())
        new.SetSheetfile(old.GetSheetfile())
    except Exception:
        pass
    new.SetAttributes(old.GetAttributes() & ~(pcbnew.FP_SMD | pcbnew.FP_THROUGH_HOLE)
                      | (new.GetAttributes() & (pcbnew.FP_SMD | pcbnew.FP_THROUGH_HOLE)))
    have = set(f.GetName() for f in new.GetFields())
    for fld in old.GetFields():
        if fld.GetName() in SKIP or fld.GetName() in have:
            continue
        try:
            nf = pcbnew.PCB_FIELD(fld)
            nf.SetParent(new)
            new.AddField(nf)
        except Exception:
            new.SetField(fld.GetName(), fld.GetText())
    for f2 in new.GetFields():
        if f2.GetName() in SKIP:
            continue
        for f1 in old.GetFields():
            if f1.GetName() == f2.GetName():
                f2.SetVisible(f1.IsVisible())
                f2.SetLayer(f1.GetLayer())
                f2.SetPosition(f1.GetPosition())
    for a, b in ((old.Reference(), new.Reference()), (old.Value(), new.Value())):
        b.SetPosition(a.GetPosition())
        b.SetTextSize(a.GetTextSize())
        b.SetTextThickness(a.GetTextThickness())
        b.SetTextAngle(a.GetTextAngle())
        b.SetVisible(a.IsVisible())
        b.SetLayer(a.GetLayer())
    nets = {}
    for p in old.Pads():
        nets.setdefault(p.GetNumber(), p.GetNet())
    for p in new.Pads():
        if p.GetNumber() in nets:
            p.SetNet(nets[p.GetNumber()])
    board.Delete(old)
    board.Add(new)
    return new


if __name__ == '__main__':
    src, dst, spec = sys.argv[1], sys.argv[2], json.loads(sys.argv[3])
    b = pcbnew.LoadBoard(src)
    for ref, libfp in spec.items():
        swap(b, ref, libfp)
        print('csere', ref, '->', libfp)
    b.Save(dst)

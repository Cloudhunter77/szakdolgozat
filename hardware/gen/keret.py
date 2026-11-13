#!/usr/bin/env python3
"""Keret a hosszú élek mentén (D106, Pali: „tervezz rögzítési pontokat, vagy hagyj keretet”) – flatpakos python.

Kilistázza / beljebb tolja azokat az alkatrészeket, amelyek udvara FRAME mm-en belül van a bal (x = 0) vagy a jobb
(x = 68) élhez. Tolásnál a padokhoz kötött sávvégek a paddal együtt mozdulnak (a többi végpont marad), a padon
álló viák is. A rögzített (locked) alkatrészekhez nem nyúl.

Használat: keret.py <be> <ki> [FRAME] [REF ...]   – REF nélkül csak listáz; REF-ekkel tol
"""
import sys

import pcbnew

src, dst = sys.argv[1], sys.argv[2]
FRAME = float(sys.argv[3]) if len(sys.argv) > 3 else 1.5
todo = set(sys.argv[4:])
b = pcbnew.LoadBoard(src)
mm, FM, O, W = pcbnew.ToMM, pcbnew.FromMM, 100.0, 68.0
for f in b.GetFootprints():
    f.BuildCourtyardCaches()
    c = f.GetCourtyard(pcbnew.F_CrtYd)
    bb = c.BBox() if c.OutlineCount() else f.GetBoundingBox(False, False)
    x0, x1 = mm(bb.GetLeft()) - O, mm(bb.GetRight()) - O
    dx = 0.0
    if x0 < FRAME:
        dx = FRAME - x0
    elif x1 > W - FRAME:
        dx = (W - FRAME) - x1
    if dx == 0:
        continue
    ref = f.GetReference()
    if not todo:
        print('%-6s %-45s x %5.2f–%5.2f  tolás %+.2f mm %s' % (ref, f.GetFPID().GetLibItemName(), x0, x1, dx,
                                                              'LOCKED' if f.IsLocked() else ''))
        continue
    if ref not in todo or f.IsLocked():
        continue
    d = pcbnew.VECTOR2I(FM(dx), 0)
    pads = list(f.Pads())
    for t in b.GetTracks():
        if t.Type() == pcbnew.PCB_VIA_T:
            if any(p.HitTest(t.GetPosition()) and p.GetNetCode() == t.GetNetCode() for p in pads):
                t.SetPosition(t.GetPosition() + d)
            continue
        for p in pads:
            if p.GetNetCode() != t.GetNetCode():
                continue
            if p.HitTest(t.GetStart()):
                t.SetStart(t.GetStart() + d)
            if p.HitTest(t.GetEnd()):
                t.SetEnd(t.GetEnd() + d)
    f.Move(d)
    print('tolva', ref, '%+.2f mm' % dx)
if todo:
    b.Save(dst)

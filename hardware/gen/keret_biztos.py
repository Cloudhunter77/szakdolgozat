#!/usr/bin/env python3
"""Keret (D106): az élhez túl közeli alkatrészek beljebb tolása egyenként, csak ha ütközésmentes – flatpakos python.

Minden jelöltnél kipróbálja a tolást (a padokhoz kötött sávvégekkel és padon álló viákkal együtt), és megnézi:
  - a mozdított padok / sávok / viák ≥ 0,2 mm-re vannak-e minden más hálótól ugyanazon a rétegen,
  - az alkatrész udvara nem lóg-e más udvarba (befoglaló téglalapokkal, 0,05 mm²-es tűréssel).
Ha ütközik, visszacsinálja, és „BONYOLULT”-ként listázza (az okkal).

Használat: keret_biztos.py <be> <ki> [FRAME]
"""
import math
import sys

import pcbnew

src, dst = sys.argv[1], sys.argv[2]
FRAME = float(sys.argv[3]) if len(sys.argv) > 3 else 1.5
CLR = 0.2
b = pcbnew.LoadBoard(src)
mm, FM, O, W = pcbnew.ToMM, pcbnew.FromMM, 100.0, 68.0
LAYERS = [l for l in (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu)]


def court_bb(f):
    f.BuildCourtyardCaches()
    c = f.GetCourtyard(pcbnew.F_CrtYd)
    bb = c.BBox() if c.OutlineCount() else f.GetBoundingBox(False, False)
    return (mm(bb.GetLeft()) - O, mm(bb.GetTop()) - O, mm(bb.GetRight()) - O, mm(bb.GetBottom()) - O)


def seg_seg(a, b_, c, d):
    def ps(p, s1, s2):
        dx, dy = s2[0] - s1[0], s2[1] - s1[1]
        L = dx * dx + dy * dy
        t = 0 if L == 0 else max(0, min(1, ((p[0] - s1[0]) * dx + (p[1] - s1[1]) * dy) / L))
        return math.hypot(p[0] - s1[0] - t * dx, p[1] - s1[1] - t * dy)
    def cross(o, p, q):
        return (p[0] - o[0]) * (q[1] - o[1]) - (p[1] - o[1]) * (q[0] - o[0])
    d1, d2, d3, d4 = cross(c, d, a), cross(c, d, b_), cross(a, b_, c), cross(a, b_, d)
    if ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0)):
        return 0.0
    return min(ps(a, c, d), ps(b_, c, d), ps(c, a, b_), ps(d, a, b_))


def rect_seg(r, s1, s2):
    x0, y0, x1, y1 = r
    if x0 <= s1[0] <= x1 and y0 <= s1[1] <= y1:
        return 0.0
    edges = [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]
    return min(seg_seg(s1, s2, e1, e2) for e1, e2 in edges)


def geo(item):
    """(rétegek, háló, alak) mm-ben: alak = ('s', p1, p2, félszél) | ('r', téglalap)."""
    if item.Type() == pcbnew.PCB_PAD_T:
        bb = item.GetBoundingBox()
        r = (mm(bb.GetLeft()) - O, mm(bb.GetTop()) - O, mm(bb.GetRight()) - O, mm(bb.GetBottom()) - O)
        lay = [l for l in LAYERS if item.IsOnLayer(l)]
        return lay, item.GetNetCode(), ('r', r)
    if item.Type() == pcbnew.PCB_VIA_T:
        p = item.GetPosition()
        c = (mm(p.x) - O, mm(p.y) - O)
        return LAYERS, item.GetNetCode(), ('s', c, c, mm(item.GetWidth(pcbnew.F_Cu)) / 2)
    s, e = item.GetStart(), item.GetEnd()
    return [item.GetLayer()], item.GetNetCode(), ('s', (mm(s.x) - O, mm(s.y) - O), (mm(e.x) - O, mm(e.y) - O),
                                                  mm(item.GetWidth()) / 2)


def dist(g1, g2):
    a, b_ = g1, g2
    if a[0] == 'r' and b_[0] == 'r':
        r1, r2 = a[1], b_[1]
        dx = max(r2[0] - r1[2], r1[0] - r2[2], 0)
        dy = max(r2[1] - r1[3], r1[1] - r2[3], 0)
        return math.hypot(dx, dy)
    if a[0] == 'r':
        a, b_ = b_, a
    if b_[0] == 'r':
        return rect_seg(b_[1], a[1], a[2]) - a[3]
    return seg_seg(a[1], a[2], b_[1], b_[2]) - a[3] - b_[3]


def conflicts(moved_items, f):
    others = [p for p in b.GetPads() if p.GetParentFootprint().GetReference() != f.GetReference()]
    others += [t for t in b.GetTracks() if not any(t.m_Uuid.AsString() == m.m_Uuid.AsString() for m in moved_items)]
    out = []
    for m in moved_items + list(f.Pads()):
        lm, nm, gm = geo(m)
        for o in others:
            lo, no, go = geo(o)
            if no == nm and nm != 0:
                continue
            if not set(lm) & set(lo):
                continue
            if dist(gm, go) < CLR:
                out.append(o.GetNetname() or o.GetClass())
                break
    cb = court_bb(f)
    for g in b.GetFootprints():
        if g.GetReference() == f.GetReference():
            continue
        ob = court_bb(g)
        w = min(cb[2], ob[2]) - max(cb[0], ob[0])
        h = min(cb[3], ob[3]) - max(cb[1], ob[1])
        if w > 0 and h > 0 and w * h > 0.05:
            out.append('udvar:' + g.GetReference())
    return sorted(set(out))


done, hard = [], []
for f in list(b.GetFootprints()):
    x0, _, x1, _ = court_bb(f)
    dx = FRAME - x0 if x0 < FRAME else ((W - FRAME) - x1 if x1 > W - FRAME else 0)
    if dx == 0:
        continue
    ref = f.GetReference()
    if f.IsLocked():
        hard.append((ref, 'rögzített (locked)'))
        continue
    d = pcbnew.VECTOR2I(FM(dx), 0)
    pads = list(f.Pads())
    moved, undo = [], []
    for t in b.GetTracks():
        if t.Type() == pcbnew.PCB_VIA_T:
            if any(p.HitTest(t.GetPosition()) and p.GetNetCode() == t.GetNetCode() for p in pads):
                undo.append(('v', t, pcbnew.VECTOR2I(t.GetPosition().x, t.GetPosition().y)))
                t.SetPosition(t.GetPosition() + d)
                moved.append(t)
            continue
        hit = False
        for p in pads:
            if p.GetNetCode() != t.GetNetCode():
                continue
            if p.HitTest(t.GetStart()):
                undo.append(('s', t, pcbnew.VECTOR2I(t.GetStart().x, t.GetStart().y)))
                t.SetStart(t.GetStart() + d)
                hit = True
            if p.HitTest(t.GetEnd()):
                undo.append(('e', t, pcbnew.VECTOR2I(t.GetEnd().x, t.GetEnd().y)))
                t.SetEnd(t.GetEnd() + d)
                hit = True
        if hit:
            moved.append(t)
    f.Move(d)
    c = conflicts(moved, f)
    if c:
        f.Move(pcbnew.VECTOR2I(-FM(dx), 0))
        for k, t, pos in undo:
            {'v': t.SetPosition, 's': t.SetStart, 'e': t.SetEnd}[k](pos)
        hard.append((ref, 'ütközne: ' + ', '.join(c[:4])))
    else:
        done.append((ref, round(dx, 2)))
print('beljebb tolva:', done)
for r, why in hard:
    print('BONYOLULT', r, '–', why)
b.Save(dst)

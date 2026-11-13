#!/usr/bin/env python3
"""SMD mérőpontok (TestPoint_Pad_D1.5mm) felrakása a NYÁK-ra a rajz szerinti útvonallal (D106) – flatpakos python.

Mindegyiket a saját hálójának egy felső rétegű (F.Cu) sávjára vagy padja mellé teszi, ahol egy 1,5 mm-es pad
(+0,25 mm rés) más hálótól, más alkatrész udvarától, a hosszú élek 1,5 mm-es keretétől szabad; a legtágasabb
helyet választja (a felirat miatt). Ha a pad nem sávra kerül, egy rövid sávval köti a legközelebbi azonos hálóhoz.

Használat: tpadd.py <be.kicad_pcb> <ki.kicad_pcb> <rajz.kicad_sch> TP8 TP9 ...
"""
import math
import re
import sys

import pcbnew

src, dst, sch = sys.argv[1], sys.argv[2], sys.argv[3]
refs = sys.argv[4:]
b = pcbnew.LoadBoard(src)
mm, FM, O = pcbnew.ToMM, pcbnew.FromMM, 100.0
V = lambda x, y: pcbnew.VECTOR2I(FM(x + O), FM(y + O))
W, H, FRAME = 68.0, 86.5, 1.5
LIB = '/app/extensions/Library/Footprints/footprints/TestPoint.pretty'
s = open(sch, encoding='utf-8').read()


def symbol_info(ref):
    i = s.find('(property "Reference" "%s"' % ref)
    a = s.rfind('\n\t(symbol\n', 0, i)
    blk = s[a:i + 3000]
    u = re.search(r'\(uuid "([^"]+)"\)', blk).group(1)
    val = re.search(r'\(property "Value" "([^"]*)"', blk).group(1)
    return u, val


def find_net(name):
    for n in (name, '/' + name):
        if b.FindNet(n):
            return b.FindNet(n)
    raise SystemExit('nincs ilyen háló: ' + name)


for ref in refs:                     # újrahelyezéskor a régi példány törlése (az udvarlista előtt!)
    old = b.FindFootprintByReference(ref)
    if old:
        b.Delete(old)
courts = []
for f in b.GetFootprints():
    f.BuildCourtyardCaches()
    c = f.GetCourtyard(pcbnew.F_CrtYd)
    if c.OutlineCount():
        courts.append(c)
zones_f = [z for z in b.Zones() if not z.GetIsRuleArea() and z.IsOnLayer(pcbnew.F_Cu)]
keepouts = [z for z in b.Zones() if z.GetIsRuleArea()]


def ok(x, y, net, placed):
    if x < FRAME + 1.0 or x > W - FRAME - 1.0 or y < 1.2 or y > H - 1.2:
        return None
    pt = V(x, y)
    for k in keepouts:
        if k.Outline().Collide(pt, FM(1.0)):
            return None
    for c in courts:
        if c.Collide(pt, FM(1.35)):
            return None
    for q in placed:
        if math.hypot(q[0] - x, q[1] - y) < 4.0:
            return None
    clear = 9.0
    gap = 0.85 if net.GetNetname() in ('V_BUS', '/GND_BUS') else 0.25   # D95: busz-oldal ↔ modul-oldal 0,8 mm
    for t in b.GetTracks():
        if not t.IsOnLayer(pcbnew.F_Cu) or t.GetNetCode() == net.GetNetCode():
            continue
        if t.HitTest(pt, FM(0.75 + gap)):
            return None
    for p in b.GetPads():
        if not p.IsOnLayer(pcbnew.F_Cu) or p.GetNetCode() == net.GetNetCode():
            continue
        if p.HitTest(pt, FM(0.75 + gap)):
            return None
    for z in zones_f:
        if z.GetNetCode() == net.GetNetCode():
            continue
        fp = z.GetFilledPolysList(pcbnew.F_Cu)
        if fp.OutlineCount() and fp.Collide(pt, FM(0.75 + gap)):
            return None
    # tágasság: a legközelebbi idegen F.Cu-pad / udvar távolsága (a feliratnak)
    for r in (3.0, 2.5, 2.0, 1.5):
        if any(c.Collide(pt, FM(r)) for c in courts):
            clear = min(clear, r)
    return clear


placed = []
for ref in refs:
    u, val = symbol_info(ref)
    net = find_net(val)
    cands = []
    for t in b.GetTracks():
        if t.Type() == pcbnew.PCB_VIA_T or t.GetNetCode() != net.GetNetCode() or t.GetLayer() != pcbnew.F_Cu:
            continue
        L = max(1, int(mm(t.GetLength()) / 0.25))
        for i in range(L + 1):
            x = mm(t.GetStart().x + (t.GetEnd().x - t.GetStart().x) * i / L) - O
            y = mm(t.GetStart().y + (t.GetEnd().y - t.GetStart().y) * i / L) - O
            cands.append((x, y, None))
    for z in zones_f:
        if z.GetNetCode() != net.GetNetCode():
            continue
        bb = z.GetBoundingBox()
        fp = z.GetFilledPolysList(pcbnew.F_Cu)
        x = mm(bb.GetLeft()) - O
        while x < mm(bb.GetRight()) - O:
            y = mm(bb.GetTop()) - O
            while y < mm(bb.GetBottom()) - O:
                if fp.Contains(V(x, y)):
                    cands.append((x, y, None))
                y += 0.5
            x += 0.5
    best = None
    for x, y, _ in cands:
        c = ok(x, y, net, placed)
        if c is not None and (best is None or c > best[0]):
            best = (c, x, y)
    stub = None
    if best is None:
        # tartalék: szabad hely a háló felső rezének 4 mm-es környezetében + rövid 0,3 mm-es bekötő sáv
        anchors = [(x, y) for x, y, _ in cands[::4]]
        for p in b.GetPads():
            if p.GetNetCode() == net.GetNetCode() and p.IsOnLayer(pcbnew.F_Cu):
                anchors.append((mm(p.GetPosition().x) - O, mm(p.GetPosition().y) - O))

        def line_ok(ax, ay, cx, cy):
            n = max(2, int(math.hypot(cx - ax, cy - ay) / 0.2))
            for i in range(n + 1):
                pt = V(ax + (cx - ax) * i / n, ay + (cy - ay) * i / n)
                for t in b.GetTracks():
                    if t.IsOnLayer(pcbnew.F_Cu) and t.GetNetCode() != net.GetNetCode() and t.HitTest(pt, FM(0.15 + 0.2)):
                        return False
                for q in b.GetPads():
                    if q.IsOnLayer(pcbnew.F_Cu) and q.GetNetCode() != net.GetNetCode() and q.HitTest(pt, FM(0.15 + 0.2)):
                        return False
                for z in zones_f:
                    if z.GetNetCode() != net.GetNetCode():
                        fz = z.GetFilledPolysList(pcbnew.F_Cu)
                        if fz.OutlineCount() and fz.Collide(pt, FM(0.15 + 0.2)):
                            return False
            return True
        for ax, ay in anchors:
            for r in (1.5, 2.0, 2.5, 3.0, 3.5, 4.0):
                for k in range(16):
                    cx, cy = ax + r * math.cos(k * math.pi / 8), ay + r * math.sin(k * math.pi / 8)
                    c = ok(cx, cy, net, placed)
                    if c is None:
                        continue
                    sc = c - 0.3 * r
                    if (best is None or sc > best[0]) and line_ok(ax, ay, cx, cy):
                        best = (sc, cx, cy)
                        stub = (ax, ay, cx, cy)
    if best is None:
        print(ref, val, 'NINCS HELY a háló közelében sem')
        continue
    _, x, y = best
    if stub:
        t = pcbnew.PCB_TRACK(b)
        t.SetLayer(pcbnew.F_Cu)
        t.SetStart(V(stub[0], stub[1]))
        t.SetEnd(V(stub[2], stub[3]))
        t.SetWidth(FM(0.3))
        t.SetNet(net)
        b.Add(t)
    fp = pcbnew.FootprintLoad(LIB, 'TestPoint_Pad_D1.5mm')
    fp.SetFPID(pcbnew.LIB_ID('TestPoint', 'TestPoint_Pad_D1.5mm'))
    fp.SetPosition(V(x, y))
    fp.SetReference(ref)
    fp.SetValue(val)
    fp.SetPath(pcbnew.KIID_PATH('/' + u))
    for p in fp.Pads():
        p.SetNet(net)
    fp.Value().SetVisible(False)
    fp.SetAttributes(fp.GetAttributes() & ~pcbnew.FP_EXCLUDE_FROM_BOM)   # a rajzon in_bom yes, mint a régi TP-k
    b.Add(fp)
    placed.append((x, y))
    print(ref, val, 'at', round(x, 2), round(y, 2), 'tágasság', best[0])
b.Save(dst)

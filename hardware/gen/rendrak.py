#!/usr/bin/env python3
"""Sávszélesség-egységesítés és a hegyes zugok kitöltése (D106, Pali) – flatpakos python.

1. Szélesség: minden sáv a {0,2 · 0,3 · 0,5 · 1,0 · 3,0} mm-es sor legközelebbi értékére kerül; döntetlennél és
   táphálón felfelé. Szélesíteni csak akkor, ha a sáv ≥ 0,2 mm-re marad minden más hálótól (a busz-oldal ↔
   modul-oldal hálóinál 0,85 mm, D95); különben lefelé. A 3 mm-nél szélesebb (nagyáramú) sávok maradnak.
2. Hegyes zug (< 90°, ugyanazon a hálón és rétegen, közös végpontban): a két sávot a csúcstól d távolságban egy
   rövid húr köti össze, ez kitölti a zugot (savcsapda ellen; Pali: „kerekítés rendben lesz”). A teljesen egymásra
   lógó (0°-os) rövid csonkok törlődnek.

Használat: rendrak.py <be> <ki>
"""
import math
import sys

import pcbnew

src, dst = sys.argv[1], sys.argv[2]
b = pcbnew.LoadBoard(src)
mm, FM, O = pcbnew.ToMM, pcbnew.FromMM, 100.0
STD = [0.2, 0.3, 0.5, 1.0, 3.0]
BUS = {'V_BUS', '/GND_BUS', '/modulmag/CAN_H', '/modulmag/CAN_L', '/modulmag/CAN_H_T', '/modulmag/CAN_L_T',
       'Net-(JP1-B)'}
LAYERS = (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu)


def xy(v):
    return (mm(v.x) - O, mm(v.y) - O)


def ps(p, s1, s2):
    dx, dy = s2[0] - s1[0], s2[1] - s1[1]
    L = dx * dx + dy * dy
    t = 0 if L == 0 else max(0, min(1, ((p[0] - s1[0]) * dx + (p[1] - s1[1]) * dy) / L))
    return math.hypot(p[0] - s1[0] - t * dx, p[1] - s1[1] - t * dy)


def seg_seg(a, b_, c, d):
    def cross(o, p, q):
        return (p[0] - o[0]) * (q[1] - o[1]) - (p[1] - o[1]) * (q[0] - o[0])
    d1, d2, d3, d4 = cross(c, d, a), cross(c, d, b_), cross(a, b_, c), cross(a, b_, d)
    if ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0)):
        return 0.0
    return min(ps(a, c, d), ps(b_, c, d), ps(c, a, b_), ps(d, a, b_))


obst = []          # (rétegek, hálókód, háló, alak)
for p in b.GetPads():
    bb = p.GetBoundingBox()
    r = (mm(bb.GetLeft()) - O, mm(bb.GetTop()) - O, mm(bb.GetRight()) - O, mm(bb.GetBottom()) - O)
    obst.append(([l for l in LAYERS if p.IsOnLayer(l)], p.GetNetCode(), p.GetNetname(), ('r', r)))
for z in b.Zones():
    if z.GetIsRuleArea():
        continue
    for l in LAYERS:
        if z.IsOnLayer(l):
            fp = z.GetFilledPolysList(l)
            obst.append(([l], z.GetNetCode(), z.GetNetname(), ('z', fp)))


def track_obst():
    out = []
    for t in b.GetTracks():
        if t.Type() == pcbnew.PCB_VIA_T:
            c = xy(t.GetPosition())
            out.append((list(LAYERS), t.GetNetCode(), t.GetNetname(), ('s', c, c, mm(t.GetWidth(pcbnew.F_Cu)) / 2), t))
        else:
            out.append(([t.GetLayer()], t.GetNetCode(), t.GetNetname(),
                        ('s', xy(t.GetStart()), xy(t.GetEnd()), mm(t.GetWidth()) / 2), t))
    return out


def seg_ok(layer, net, netname, a, c, hw, skip, tobs):
    need = 0.85 if netname in BUS else 0.2
    for lay, nc, nn, g, *rest in obst + tobs:
        if nc == net or layer not in lay:
            continue
        if rest and rest[0] is skip:
            continue
        if (nn in BUS) != (netname in BUS):
            gap = 0.85
        else:
            gap = need if netname in BUS else 0.2
        if g[0] == 'r':
            x0, y0, x1, y1 = g[1]
            if x0 - gap - hw <= a[0] <= x1 + gap + hw and y0 - gap - hw <= a[1] <= y1 + gap + hw:
                return False
            edges = [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]
            if min(seg_seg(a, c, e1, e2) for e1, e2 in edges) - hw < gap:
                return False
        elif g[0] == 's':
            if seg_seg(a, c, g[1], g[2]) - hw - g[3] < gap:
                return False
        else:
            n = max(2, int(math.hypot(c[0] - a[0], c[1] - a[1]) / 0.2))
            for i in range(n + 1):
                pt = pcbnew.VECTOR2I(FM(a[0] + (c[0] - a[0]) * i / n + O), FM(a[1] + (c[1] - a[1]) * i / n + O))
                if g[1].OutlineCount() and g[1].Collide(pt, FM(hw + gap)):
                    return False
    return True


def power(n):
    return n.startswith('+') or n in ('GND', 'V_BUS', '/GND_BUS', 'VUSB', 'VIN_BUCK', '/GND_IN') or 'COIL' in n \
        or n.startswith('SUP') or n.endswith('_P')


# 1. szélesség
tobs = track_obst()
stat = {'keep': 0, 'up': 0, 'down': 0, 'wide': 0}
for t in list(b.GetTracks()):
    if t.Type() == pcbnew.PCB_VIA_T or t.Type() == pcbnew.PCB_ARC_T:
        continue
    w = round(mm(t.GetWidth()), 3)
    if w in STD:
        stat['keep'] += 1
        continue
    if w > 3.0:
        stat['wide'] += 1
        continue
    lo = max([s for s in STD if s < w], default=STD[0])
    hi = min([s for s in STD if s > w], default=STD[-1])
    up_first = (hi - w) < (w - lo) or ((hi - w) == (w - lo) and power(t.GetNetname())) or w < 0.2
    target = lo
    if up_first or (power(t.GetNetname()) and hi - w <= 0.25):
        if seg_ok(t.GetLayer(), t.GetNetCode(), t.GetNetname(), xy(t.GetStart()), xy(t.GetEnd()), hi / 2, t, tobs):
            target = hi
    t.SetWidth(FM(target))
    stat['up' if target > w else 'down'] += 1
print('szélesség:', stat)

# 2. hegyes zugok
tobs = track_obst()
ends = {}
for t in b.GetTracks():
    if t.Type() != pcbnew.PCB_TRACE_T:
        continue
    for a, c in ((t.GetStart(), t.GetEnd()), (t.GetEnd(), t.GetStart())):
        ends.setdefault((a.x, a.y, t.GetLayer(), t.GetNetCode()), []).append((t, c, t.m_Uuid.AsString()))
chords, removed, skipped = 0, 0, 0
dead = set()
todel = []
for (x, y, layer, net), lst in ends.items():
    for i in range(len(lst)):
        for j in range(i + 1, len(lst)):
            (t1, e1, k1), (t2, e2, k2) = lst[i], lst[j]
            if k1 in dead or k2 in dead:
                continue
            v1 = (e1.x - x, e1.y - y)
            v2 = (e2.x - x, e2.y - y)
            n1, n2 = math.hypot(*v1), math.hypot(*v2)
            if n1 < 1 or n2 < 1:
                continue
            ang = math.degrees(math.acos(max(-1, min(1, (v1[0] * v2[0] + v1[1] * v2[1]) / (n1 * n2)))))
            if ang >= 89.5:
                continue
            if ang < 1.0:
                # egymásra lógó csonk: a rövidebb törölhető, ha a túlsó vége a hosszabbon van
                short, long_ = (t1, t2) if n1 < n2 else (t2, t1)
                se = short.GetEnd() if (short.GetStart().x, short.GetStart().y) == (x, y) else short.GetStart()
                if ps(xy(se), xy(long_.GetStart()), xy(long_.GetEnd())) < 0.005:
                    dead.add(k1 if short is t1 else k2)
                    todel.append(short)
                    removed += 1
                continue
            w1, w2 = mm(t1.GetWidth()), mm(t2.GetWidth())
            wc = min(w1, w2)
            P = (mm(x) - O, mm(y) - O)
            u1 = (v1[0] / n1, v1[1] / n1)
            u2 = (v2[0] / n2, v2[1] / n2)
            done = False
            for f in (1.6, 1.2, 0.9):
                d = f * max(w1, w2) / max(math.sin(math.radians(ang) / 2) * 2, 0.5)
                if d > 0.8 * mm(min(n1, n2)):
                    continue
                A = (P[0] + u1[0] * d, P[1] + u1[1] * d)
                B = (P[0] + u2[0] * d, P[1] + u2[1] * d)
                if seg_ok(layer, net, t1.GetNetname(), A, B, wc / 2, None, tobs):
                    c = pcbnew.PCB_TRACK(b)
                    c.SetLayer(layer)
                    c.SetStart(pcbnew.VECTOR2I(FM(A[0] + O), FM(A[1] + O)))
                    c.SetEnd(pcbnew.VECTOR2I(FM(B[0] + O), FM(B[1] + O)))
                    c.SetWidth(FM(wc))
                    c.SetNet(t1.GetNet())
                    b.Add(c)
                    chords += 1
                    done = True
                    break
            if not done:
                skipped += 1
for t in todel:
    b.Delete(t)
print('hegyes zug: kitöltve %d, csonk törölve %d, kihagyva (nem fér) %d' % (chords, removed, skipped))
b.Save(dst)

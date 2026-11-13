#!/usr/bin/env python3
"""Alkatrészek leszedése a nagyáramú sávról (D110) – flatpakos python.

Használat: torzsrol.py [-v] <be> <ki> TÉTEL [TÉTEL ...]
  REF          a legközelebbi nagyáramú (≥ 2,4 mm-es, F.Cu) sávtól elfelé tolja, amíg az udvara nem lóg bele (+ RES mm);
               a padokhoz kötött sávvégek és padon álló viák vele mozdulnak (a saját csonkjai nem számítanak sávnak)
  REF@dx,dy    pontosan ennyivel tolja (mm), a sávvégekkel együtt – helycsinálás a szomszédoknak
  REF!         mérőpont: a sávot NEM húzza el, a pont a sáv mellé kerül, és 0,5 mm-es csonk köti a sáv tengelyéhez
Irányok: a merőleges és ± 20…180°; távolság 0,1 mm-es lépésben, legfeljebb MAX mm. Egy elmozdítás csak akkor marad, ha
  - az udvar nem lóg a nagyáramú sávba (REF, REF!) és nem fedi más alkatrész udvarát,
  - a mozdított padok / sávok / viák / csonk minden más hálótól ≥ 0,2 mm-re vannak (a nagyáramú hálóktól 0,3, a busz-oldal
    ↔ modul-oldal között 0,85 mm – D95), ugyanazon a rézrétegen.
"""
import math
import re
import sys

import pcbnew

mm, FM = pcbnew.ToMM, pcbnew.FromMM
ERR = FM(0.005)
RES, MAX, CSONK = 0.1, 3.5, 0.5
VERBOSE = '-v' in sys.argv
if VERBOSE:
    sys.argv.remove('-v')
be, ki, TETELEK = sys.argv[1], sys.argv[2], sys.argv[3:]
b = pcbnew.LoadBoard(be)
TORZS = re.compile(r'^(/?PGND_SH|/GND_IN|GND|/?\+24V_(IN|RAIL|B\d)|/CH\d_D)$')
NAGY = re.compile(r'^(/?\+24V_(IN|RAIL|B\d)|/CH\d_D|/?PGND_SH|/GND_IN)$')
BUS = {'V_BUS', '/GND_BUS', '/modulmag/CAN_H', '/modulmag/CAN_L', '/modulmag/CAN_H_T', '/modulmag/CAN_L_T', 'Net-(JP1-B)'}
CU = [pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu]
SZOGEK = (0, 20, -20, 40, -40, 60, -60, 90, -90, 120, -120, 150, -150, 180)


def poly(item, layer, infl=0.0):
    ps = pcbnew.SHAPE_POLY_SET()
    item.TransformShapeToPolygon(ps, layer, FM(infl) if infl > 0 else 0, ERR, pcbnew.ERROR_OUTSIDE)
    return ps


def atfed(a, c):
    x = pcbnew.SHAPE_POLY_SET(a)
    x.BooleanIntersection(c)
    return x.Area() / 1e12


def udvar(f):
    f.BuildCourtyardCaches()
    return pcbnew.SHAPE_POLY_SET(f.GetCourtyard(pcbnew.F_CrtYd))


def kapcsolt(f):
    """A padokhoz kötött sávvégek és viák: [(elem, 'v'|'s'|'e')]."""
    pads = list(f.Pads())
    out = []
    for t in b.GetTracks():
        if t.Type() == pcbnew.PCB_VIA_T:
            if any(p.GetNetCode() == t.GetNetCode() and p.HitTest(t.GetPosition()) for p in pads):
                out.append((t, 'v'))
            continue
        for p in pads:
            if p.GetNetCode() != t.GetNetCode():
                continue
            if p.HitTest(t.GetStart()):
                out.append((t, 's'))
            if p.HitTest(t.GetEnd()):
                out.append((t, 'e'))
    return out


def torzs(kiveve=()):
    ids = {t.m_Uuid.AsString() for t in kiveve}
    ps, segs = pcbnew.SHAPE_POLY_SET(), []
    for t in b.GetTracks():
        if (t.Type() != pcbnew.PCB_VIA_T and t.GetLayer() == pcbnew.F_Cu and TORZS.match(t.GetNetname())
                and mm(t.GetWidth()) >= 2.4 and t.m_Uuid.AsString() not in ids):
            t.TransformShapeToPolygon(ps, pcbnew.F_Cu, 0, ERR, pcbnew.ERROR_INSIDE)
            segs.append(t)
    return ps, segs


def vetulet(c, t):
    s, e = t.GetStart(), t.GetEnd()
    dx, dy = e.x - s.x, e.y - s.y
    L = dx * dx + dy * dy
    tt = 0 if L == 0 else max(0, min(1, ((c.x - s.x) * dx + (c.y - s.y) * dy) / L))
    return pcbnew.VECTOR2I(int(s.x + tt * dx), int(s.y + tt * dy))


def eltol(f, kap, d):
    f.Move(d)
    for t, k in kap:
        if k == 'v':
            t.SetPosition(t.GetPosition() + d)
        elif k == 's':
            t.SetStart(t.GetStart() + d)
        else:
            t.SetEnd(t.GetEnd() + d)


def hezag(n1, n2):
    if (n1 in BUS) != (n2 in BUS):
        return 0.85
    return 0.3 if (NAGY.match(n1) or NAGY.match(n2)) else 0.2


def utkozes(f, mozgo):
    """mozgo: a mozdított sávok/viák/csonk listája; None, ha nincs ütközés, különben az ok."""
    mozgo_ids = {t.m_Uuid.AsString() for t in mozgo}
    sajat = [(p, p.GetNetname()) for p in f.Pads()] + [(t, t.GetNetname()) for t in mozgo]
    tobbi = [(p, p.GetNetname()) for g in b.GetFootprints() if g.GetReference() != f.GetReference() for p in g.Pads()]
    tobbi += [(t, t.GetNetname()) for t in b.GetTracks() if t.m_Uuid.AsString() not in mozgo_ids]
    for m, mn in sajat:
        mb = m.GetBoundingBox()
        mb.Inflate(FM(1.0))
        kozel = [(o, on) for o, on in tobbi if mb.Intersects(o.GetBoundingBox())]
        for l in CU:
            if not m.IsOnLayer(l):
                continue
            for o, on in kozel:
                if (on == mn and on != '') or not o.IsOnLayer(l):
                    continue
                if atfed(poly(m, l, hezag(mn, on) - 0.001), poly(o, l)) > 1e-6:
                    return '%s ↔ %s (%s)' % (mn or '–', on or '–', b.GetLayerName(l))
    u = udvar(f)
    for g in b.GetFootprints():
        if g.GetReference() == f.GetReference() or g.GetLayer() != f.GetLayer():
            continue
        if atfed(u, udvar(g)) > 0.001:
            return 'udvar: ' + g.GetReference()
    return None


def kilog(f, tp):
    u = udvar(f)
    u.Inflate(FM(RES), pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, ERR)
    return atfed(u, tp) > 1e-4


for tetel in TETELEK:
    m = re.match(r'^([A-Z]+\d+)(?:@(-?[\d.]+),(-?[\d.]+)|(!))?$', tetel)
    ref = m.group(1)
    f = b.FindFootprintByReference(ref)
    if m.group(2) is not None:                                     # pontos eltolás
        kap = kapcsolt(f)
        d = pcbnew.VECTOR2I(FM(float(m.group(2))), FM(float(m.group(3))))
        eltol(f, kap, d)
        ok = utkozes(f, [t for t, _ in kap])
        if ok:
            eltol(f, kap, pcbnew.VECTOR2I(-d.x, -d.y))
        print(ref, 'eltolva %s, %s mm' % (m.group(2), m.group(3)) if not ok else 'NEM tolható (%s)' % ok)
        continue
    meropont = m.group(4) == '!'
    kap = [] if meropont else kapcsolt(f)
    tp, segs = torzs(kiveve=[] if meropont else [t for t, k in kap if k != 'v'])
    if not kilog(f, tp):
        print(ref, 'nem lóg a sávba – marad')
        continue
    c = f.GetPosition()
    legk = min(segs, key=lambda t: (vetulet(c, t) - c).EuclideanNorm())
    v = c - vetulet(c, legk)
    n = v.EuclideanNorm()
    if n < FM(0.05):                                                # a tengelyen ül: merőleges a szegmensre
        s, e = legk.GetStart(), legk.GetEnd()
        L = math.hypot(e.x - s.x, e.y - s.y)
        ux, uy = -(e.y - s.y) / L, (e.x - s.x) / L
    else:
        ux, uy = v.x / n, v.y / n
    kesz = None
    for dist10 in range(1, int(MAX * 10) + 1):
        for szog in SZOGEK:
            a = math.radians(szog)
            vx, vy = ux * math.cos(a) - uy * math.sin(a), ux * math.sin(a) + uy * math.cos(a)
            d = pcbnew.VECTOR2I(FM(vx * dist10 / 10), FM(vy * dist10 / 10))
            eltol(f, kap, d)
            ok2 = 'sáv' if kilog(f, tp) else None
            csonk = None
            if ok2 is None and meropont:
                pad = next(iter(f.Pads()))
                p = pad.GetPosition()
                cel = min((vetulet(p, t) for t in segs if t.GetNetCode() == pad.GetNetCode()),
                          key=lambda q: (q - p).EuclideanNorm())
                csonk = pcbnew.PCB_TRACK(b)
                csonk.SetLayer(pcbnew.F_Cu)
                csonk.SetStart(p)
                csonk.SetEnd(cel)
                csonk.SetWidth(FM(CSONK))
                csonk.SetNet(pad.GetNet())
                b.Add(csonk)
            if ok2 is None:
                ok2 = utkozes(f, [t for t, _ in kap] + ([csonk] if csonk else []))
            if VERBOSE and szog in (0, 90, -90, 180) and dist10 % 5 == 0:
                print('   ', ref, dist10 / 10, szog, ok2)
            if ok2 is None:
                kesz = (dist10 / 10, szog, vx * dist10 / 10, vy * dist10 / 10, csonk)
                break
            if csonk:
                b.Remove(csonk)
            eltol(f, kap, pcbnew.VECTOR2I(-d.x, -d.y))
        if kesz:
            break
    if kesz:
        print(ref, 'eltolva %.1f mm (%+d°) → dx %.2f, dy %.2f mm%s' % (kesz[:4] + (
            ', csonk %.2f mm' % mm(kesz[4].GetLength()) if kesz[4] else '',)))
    else:
        print(ref, 'NEM SIKERÜLT %.1f mm-en belül' % MAX)
pcbnew.SaveBoard(ki, b)

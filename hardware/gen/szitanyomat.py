# Szitanyomat: a hivatkozási jelek elrendezése (nem lóg padra / egymásra, 1,0 / 0,8 mm) + egyéni feliratok (címkék JSON-ból).
# Használat (flatpakos python): szitanyomat.py <be.kicad_pcb> <ki.kicad_pcb> <címkék.json>   – D102 (Claude, 2026-11-06)
import pcbnew, sys, math, json
src,dst=sys.argv[1],sys.argv[2]
b=pcbnew.LoadBoard(src)
mm=pcbnew.ToMM; FM=pcbnew.FromMM; O=100.0
V=lambda x,y: pcbnew.VECTOR2I(FM(x),FM(y))
def bb(box): return (mm(box.GetLeft()),mm(box.GetTop()),mm(box.GetRight()),mm(box.GetBottom()))
def inter(a,b,m=0.0): return a[0]<b[2]+m and b[0]<a[2]+m and a[1]<b[3]+m and b[1]<a[3]+m
def iarea(a,b):
    w=min(a[2],b[2])-max(a[0],b[0]); h=min(a[3],b[3])-max(a[1],b[1]); return w*h if w>0 and h>0 else 0
BX0,BY0,BX1,BY1=O,O,O+68,O+86.5
# --- obstacles
padsF=[];padsB=[]
for p in b.GetPads():
    if p.IsOnLayer(pcbnew.F_Mask) or (p.IsOnLayer(pcbnew.F_Cu) and p.GetAttribute()!=pcbnew.PAD_ATTRIB_NPTH): padsF.append(bb(p.GetBoundingBox()))
    if p.IsOnLayer(pcbnew.B_Mask) or p.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH,pcbnew.PAD_ATTRIB_NPTH): padsB.append(bb(p.GetBoundingBox()))
holes=[]
silk=[]   # (bbox, item)
silkB=[]
court={}
for f in b.GetFootprints():
    f.BuildCourtyardCaches()
    cy=f.GetCourtyard(pcbnew.F_CrtYd)
    court[f.GetReference()]=bb(cy.BBox()) if cy.OutlineCount() else bb(f.GetBoundingBox(False))
    for it in f.GraphicalItems():
        if it.GetLayer() in (pcbnew.F_SilkS,pcbnew.B_SilkS):
            L=silk if it.GetLayer()==pcbnew.F_SilkS else silkB
            if it.GetClass() in ('PCB_SHAPE','FP_SHAPE'): L.append((bb(it.GetBoundingBox()),it))
            else: L.append((bb(it.GetBoundingBox()),None))
for d in b.GetDrawings():
    if d.GetLayer()==pcbnew.F_SilkS: silk.append((bb(d.GetBoundingBox()),None if 'TEXT' in d.GetClass() else d))
placed=[];placedB=[]
def hard_ok(t,back=False):
    pads=padsB if back else padsF; pl=placedB if back else placed; sl=silkB if back else silk
    if t[0]<BX0+0.5 or t[1]<BY0+0.5 or t[2]>BX1-0.5 or t[3]>BY1-0.5: return False
    for p in pads:
        if inter(t,p,0.12): return False
    for q in pl:
        if inter(t,q,0.2): return False
    for sb,it in sl:
        if not inter(t,sb,0.15): continue
        if it is None: return False
        # sample points of text box against the shape outline
        x0,y0,x1,y1=t[0]-0.15,t[1]-0.15,t[2]+0.15,t[3]+0.15
        nx=max(2,int((x1-x0)/0.15)); ny=max(2,int((y1-y0)/0.15))
        w=it.GetWidth()//2+FM(0.05)
        for i in range(nx+1):
            for j in range(ny+1):
                if it.HitTest(V(x0+(x1-x0)*i/nx,y0+(y1-y0)*j/ny),w): return False
    return True
def setup(txt,size,ang,x,y):
    txt.SetTextSize(V(size,size)); txt.SetTextThickness(FM(0.15))
    txt.SetTextAngle(pcbnew.EDA_ANGLE(ang,pcbnew.DEGREES_T))
    txt.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER); txt.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
    txt.SetPosition(V(x,y))
    return bb(txt.GetBoundingBox())
def candidates(txt,C,cx,cy,sizes=(1.0,0.8),angs=(0,90),inside=True):
    out=[]
    for s in sizes:
        for a in angs:
            t=setup(txt,s,a,0,0); w,h=t[2]-t[0],t[3]-t[1]
            for g in (0.1,-0.25,0.6):
                for y in (C[1]-g-h/2, C[3]+g+h/2):
                    n=int((C[2]-C[0]+w)/0.25)+1
                    for i in range(n+1):
                        out.append((s,a,C[0]-w/2+ (C[2]-C[0]+w)*i/max(n,1), y))
                for x in (C[0]-g-w/2, C[2]+g+w/2):
                    n=int((C[3]-C[1]+h)/0.25)+1
                    for i in range(n+1):
                        out.append((s,a,x, C[1]-h/2+(C[3]-C[1]+h)*i/max(n,1)))
            if inside: out.append((s,a,cx,cy))
    return out
def score(t,s,a,x,y,ref,cx,cy,C,pref_ang):
    sc=math.hypot((x-cx),(y-cy))*0.6
    for r,c in court.items():
        if r==ref: continue
        sc+=25*iarea(t,c)
    own=iarea(t,C)
    sc+= 3*own/max((t[2]-t[0])*(t[3]-t[1]),1e-6)
    if s<1.0: sc+=1.5
    if a!=pref_ang: sc+=0.4
    return sc
def place(txt,ref,C,cx,cy,pref_ang,**kw):
    best=None
    for (s,a,x,y) in candidates(txt,C,cx,cy,**kw):
        t=setup(txt,s,a,x,y)
        if not hard_ok(t): continue
        sc=score(t,s,a,x,y,ref,cx,cy,C,pref_ang)
        if best is None or sc<best[0]: best=(sc,s,a,x,y,t)
    return best
hidden=[];res={}
import re
PRIO=set('J1 J2 J3 J4 J5 J6 J7 J8 JP1 JP2 JP3 JP4 JP5 SW1 SW2 U1 U2 U3 U4 U5 U6 U9 U10 U12 Q1 L1 L2 L3 F1 D2 D3 D8 Y1'.split())
def place_refs(pred):
    fps=[f for f in b.GetFootprints() if pred(f.GetReference())]
    # order: most constrained first (count feasible ignoring texts)
    info=[]
    for f in fps:
        r=f.Reference(); C=court[f.GetReference()]; c=f.GetPosition()
        pref=0 if (C[2]-C[0])>=(C[3]-C[1]) else 90
        n=0
        for (s,a,x,y) in candidates(r,C,mm(c.x),mm(c.y)):
            if hard_ok(setup(r,s,a,x,y)): n+=1
        info.append((n,f,pref))
    info.sort(key=lambda z:z[0])

    for n,f,pref in info:
        r=f.Reference(); C=court[f.GetReference()]; c=f.GetPosition()
        best=place(r,f.GetReference(),C,mm(c.x),mm(c.y),pref)
        if best is None:
            r.SetVisible(False); hidden.append(f.GetReference()); continue
        sc,s,a,x,y,t=best
        setup(r,s,a,x,y); r.SetVisible(True); r.SetLayer(pcbnew.F_SilkS); placed.append(t)
        res[f.GetReference()]=(round(sc,1),s,a)
place_refs(lambda r: r in PRIO)
# --- custom labels
def label(text,anchor,radius=4.0,layer=pcbnew.F_SilkS,size=(1.0,0.8),angs=(0,),dxmax=99):
    tx=pcbnew.PCB_TEXT(b); tx.SetText(text); tx.SetLayer(layer)
    if layer==pcbnew.B_SilkS: tx.SetMirrored(True)
    ax,ay=anchor[0]+O,anchor[1]+O
    best=None
    for s in size:
        for a in angs:
            for dx in [i*0.25 for i in range(-int(radius*4),int(radius*4)+1)]:
                for dy in [i*0.25 for i in range(-int(radius*4),int(radius*4)+1)]:
                    if dx*dx+dy*dy>radius*radius or abs(dx)>dxmax: continue
                    t=setup(tx,s,a,ax+dx,ay+dy)
                    back=(layer==pcbnew.B_SilkS)
                    if not hard_ok(t,back): continue
                    if not back and any(iarea(t,c)>0.15 for c in court.values()): continue
                    sc=math.hypot(dx,dy)+(1.5 if s<1 else 0)+(0 if back else sum(25*iarea(t,c) for c in court.values()))
                    if best is None or sc<best[0]: best=(sc,s,a,ax+dx,ay+dy,t)
    if best is None: return None
    sc,s,a,x,y,t=best; setup(tx,s,a,x,y); b.Add(tx)
    (placedB if layer==pcbnew.B_SilkS else placed).append(t)
    return (text,round(x-O,2),round(y-O,2),s,round(sc,1))
labels=json.load(open(sys.argv[3]))
lres=[]
for L in labels:
    r=label(L['text'],L['at'],L.get('r',4.0),pcbnew.B_SilkS if L.get('back') else pcbnew.F_SilkS,tuple(L.get('size',[1.0,0.8])),tuple(L.get('angs',[0])),L.get('dx',99))
    lres.append(r if r else ('FAILED',L['text']))
place_refs(lambda r: r not in PRIO)
b.Save(dst)
print('hidden',hidden)
print('labels',lres)
small=[k for k,v in res.items() if v[1]<1.0]
print('0.8mm refs',len(small),small)

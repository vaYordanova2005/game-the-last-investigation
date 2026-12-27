"""
The hanged man's head in the finale (finale_hanged_head): the detective's own face, from the user's picture of him
(Art/Source/Reference/Photos/detective_face.jpg). In the game itself he stays make_hanged_man.py's, in the dark.

    blender --background --factory-startup --python Tools/make_finale_head.py -- dump
    python Tools/make_finale_head.py fit        (numpy, scipy, Pillow)
    python Tools/make_finale_head.py paint
    blender --background --factory-startup --python Tools/make_finale_head.py -- build
    then build_art.py -ArtStage=models -ArtOnly=finale_hanged_head

dump: make_hanged_man.py's man standing straight, his lids shut. fit: the head turned as the picture's is, and its
eyes, brows, nose, mouth, chin and outline moved to where they are in the picture, the same on both sides.
paint: the picture laid on that head with its light taken off; the side it does not show comes from the other.
build: the same moves on the man as he hangs, his hair laid as cards, the noose; exported.
Steps are kept in Saved/Head.
"""
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/") + "/"
H = ROOT + "Saved/Head/"
NAME = "finale_hanged_head"
LIDS = 0.55


def scalp(p, z0):
    """How far inside his hairline a point of the straight head is, in metres: over the forehead, down past the
    temples in front of the ears, over the ears, and to the nape behind them."""
    import numpy as np
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    low = np.interp(y, (-0.092, -0.082, -0.068, -0.063, -0.032, -0.020, 0.02), (0.050, 0.008, 0.004, 0.043, 0.043, -0.005, -0.045))
    crown = z - z0 - 0.088 - 0.006 * np.sin(x * 170 + 1) - 0.004 * np.sin(x * 410)
    side = np.minimum(z - z0 - low, y + 0.086 + 0.004 * np.sin(z * 300))
    return np.maximum(crown, side)


def human(pose):
    """make_hanged_man.py's body with its lids shut; pose=False stands him straight."""
    sys.path.insert(0, ROOT + "Tools")
    import make_hanged_man as M
    if not pose:
        M.POSE = ()
    targets = M.mpfb()[3]
    macro = targets.reapply_macro_details

    def apply(body, *args, **kwargs):
        out = macro(body, *args, **kwargs)
        root = os.path.join(os.path.dirname(sys.modules[targets.__module__].__file__), "..", "data", "targets", "expression", "units", "caucasian")
        for name in ("eye-left-closure", "eye-right-closure"):
            key = targets.load_target(body, os.path.join(root, name + ".target.gz"), weight=LIDS, name=name)
            (key or body.data.shape_keys.key_blocks[name]).value = LIDS
        return out
    targets.reapply_macro_details = staticmethod(apply)
    pieces, landmarks = M.build_human()
    return M, pieces, landmarks


def dump():
    import bpy
    import numpy as np
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _, pieces, _ = human(False)
    skin = next(o for o in pieces if o.name.startswith("Skin")).data
    skin.calc_loop_triangles()
    loops = np.array([t.loops[:] for t in skin.loop_triangles])
    uv = np.array([u.uv[:] for u in skin.uv_layers.active.data])
    image = next(n.image for n in skin.materials[0].node_tree.nodes if n.type == "TEX_IMAGE")
    os.makedirs(H, exist_ok=True)
    np.savez(H + "neutral.npz", co=np.array([v.co[:] for v in skin.vertices]), tri=np.array([t.vertices[:] for t in skin.loop_triangles]),
             uv=uv[loops])
    with open(H + "skin.txt", "w") as f:
        f.write(bpy.path.abspath(image.filepath))


def fit():
    import numpy as np
    from scipy.interpolate import RBFInterpolator
    from scipy.optimize import least_squares
    from scipy.spatial.transform import Rotation as Ro
    d=np.load(H+'neutral.npz'); co,tri=d['co'],d['tri']
    z0=co[:,2].max()-0.14
    def front(px,py):
        x,z=(px-500)*.00032,z0-(py-500)*.00032
        T=co[tri]; a,b,c=T[:,0],T[:,1],T[:,2]
        den=(b[:,2]-c[:,2])*(a[:,0]-c[:,0])+(c[:,0]-b[:,0])*(a[:,2]-c[:,2]); den=np.where(abs(den)<1e-12,1e-12,den)
        l=((b[:,2]-c[:,2])*(x-c[:,0])+(c[:,0]-b[:,0])*(z-c[:,2]))/den; m=((c[:,2]-a[:,2])*(x-c[:,0])+(a[:,0]-c[:,0])*(z-c[:,2]))/den; n=1-l-m
        ok=(l>=-1e-6)&(m>=-1e-6)&(n>=-1e-6); y=(l*a[:,1]+m*b[:,1]+n*c[:,1])[ok].min(); return np.array((x,y,z))
    def side(px,py,x): return np.array((x,-0.02+(px-500)*.00032,z0-(py-500)*.00032))
    # name: model point (his left side), photo of his left, photo of his right (None: hidden)
    P={'eyeout':(front(650,430),(774,189),(673,190)),'eyein':(front(562,433),(732,190),(704,192)),'eyelid':(front(605,418),(748,183),(688,186)),
    'browin':(front(560,372),(728,178),(702,180)),'browpk':(front(625,352),(757,172),(676,174)),'browout':(front(672,385),(785,186),None),
    'wing':(front(553,556),(736,232),(700,234)),'mouth':(front(577,662),(749,264),(696,264)),
    'eartop':(side(405,402,.084),(828,167),None),'earlobe':(side(385,572,.076),(810,226),None),'jaw':(side(320,700,.060),(800,258),None),
    'tip':(front(500,538),(715,229),0),'sub':(front(500,592),(717,242),0),'nasion':(front(500,425),(712,190),0),'sto':(front(500,656),(718,265),0),
    'lipup':(front(500,640),(716,259),0),'liplow':(front(500,692),(719,273),0),'chinpit':(front(500,712),(719,281),0),'chin':(front(500,793),(722,308),0)}
    M,U,W,key=[],[],[],[]
    for k,(p,a,b) in P.items():
        w=.35 if k in('jaw','eartop','earlobe','eyeout','eyein') else 1
        M.append(p);U.append(a);W.append(w);key.append((k,1))
        if b: M.append(p*(-1,1,1));U.append(b);W.append(w);key.append((k,-1))
    M,U,W=np.array(M),np.array(U,float),np.array(W)
    c0=np.array((0,-0.09,z0))
    def view(v,q):   # q: scale, yaw, pitch, roll, tx, ty ; camera frame: right,down
        R=Ro.from_euler('zxy',q[1:4]).as_matrix(); r=(v-c0)@R.T
        # mild perspective: camera 1.6 m off
        s=q[0]*1.6/(1.6+r[:,1]); return np.stack([q[4]+s*r[:,0],q[5]-s*r[:,2]],1),r
    def res(q): return ((view(M,q)[0]-U)*W[:,None]).ravel()
    best=min((least_squares(res,(900,y,0,0,730,215)) for y in (-.6,0,.85)),key=lambda r:r.cost); q=best.x
    print('pose scale %.0f yaw %.1f pitch %.1f roll %.1f'%(q[0],*np.degrees(q[1:4])),'rms',np.sqrt(np.mean((view(M,q)[0]-U)**2)))
    for (k,s),e in zip(key,view(M,q)[0]-U): print(k,s,np.round(e,1),end='; ')
    print()
    # his right-hand outline in the photo: row -> column
    rows=np.array((150,175,200,218,235,250,265,280)); cols=np.array((664.5,665,666,669,672,677,684,691.5))
    names=sorted({k for k,_ in key}); mid={k for k in P if P[k][2]==0}
    head=co[:,2]>z0-.13
    D=np.zeros_like(co); extra=[]
    def solve(q,extra):
        n=len(names); base=np.array([P[k][0] for k in names]+[e[0]*(-1,1,1) for e in extra]); N=len(base)
        def unpack(x): return x.reshape(N,3)
        def f(x):
            o=unpack(x); r=[]
            for (k,s),u,w in zip(key,U,W):
                i=names.index(k); r.append(((base[i]+o[i])*(s,1,1),u,w))
            for j,e in enumerate(extra): r.append(((base[n+j]+o[n+j])*(-1,1,1),(e[1],None),.8))
            pts=np.array([a[0] for a in r]); p,_=view(pts,q); out=[]
            for a,b in zip(p,r):
                out.append((a[0]-b[1][0])*b[2]); out.append(0 if b[1][1] is None else (a[1]-b[1][1])*b[2])
            reg=o*np.array((130,260,130)); 
            midx=[o[names.index(k),0]*5000 for k in mid]
            return np.concatenate([out,reg.ravel(),midx])
        return base,unpack(least_squares(f,np.zeros(N*3)).x)
    for it in range(4):
        base,o=solve(q,extra)
        allb=np.concatenate([base,base*(-1,1,1)]); allo=np.concatenate([o,o*(-1,1,1)])
        # far points that stay: the back of the head and the neck
        far=co[(co[:,1]>.02)&(co[:,2]>z0-.12)][::60]; low=co[(co[:,2]<z0-.115)&(co[:,2]>z0-.2)&(abs(co[:,0])<.09)][::25]
        A=np.concatenate([allb,far,low]); B=np.concatenate([allo,far*0,low*0]); A,ix=np.unique(np.round(A,5),axis=0,return_index=True); B=B[ix]
        near=(co[:,2]>z0-.25)&(abs(co[:,0])<.12)
        D[:]=0; D[near]=RBFInterpolator(A,B,kernel='thin_plate_spline',smoothing=2e-6)(co[near])
        new=co+D
        # the outline again: which vertex is outermost on each row
        p,_=view(new,q); extra=[]
        face=near&(abs(co[:,1])<.2)&(co[:,1]<.0)
        for r,c in zip(rows,cols):
            m=np.where(face&(abs(p[:,1]-r)<5))[0]; i=m[p[m,0].argmin()]; extra.append((co[i],c+0.0)); 
            if it==3: print('row',r,'outline',round(p[i,0],1),'want',c)
    p,_=view((base+o)[[names.index(k) for k,_ in key]]*[(s,1,1) for _,s in key],q); print('left over rms',np.sqrt(np.mean((p-U)**2)),'largest move cm',np.round(100*np.abs(D[head]).max(0),2))
    # Shut lids fold in under themselves at the corners: smoothed out, so that the picture's own eyes lie on them.
    edges=np.unique(np.sort(np.concatenate([tri[:,[0,1]],tri[:,[1,2]],tri[:,[2,0]]]),1),axis=0)
    deg=np.bincount(edges.ravel(),minlength=len(new))[:,None]
    k=np.zeros(len(new))
    for side_ in (1,-1):
        e=(co-np.array((side_*.0335,0,z0+.0235)))/np.array((.026,1,.0145)); e=np.where(co[:,1]<-.075,np.hypot(e[:,0],e[:,2]),9); k=np.maximum(k,np.clip((1.25-e)/.45,0,1))
    for _ in range(14):
        a=np.zeros_like(new); np.add.at(a,edges[:,0],new[edges[:,1]]); np.add.at(a,edges[:,1],new[edges[:,0]]); new=new+(a/np.maximum(deg,1)-new)*(.55*k)[:,None]
    np.savez(H+'fit.npz',new=new,q=q,c0=c0,M=(base+o)[[names.index(k) for k,_ in key]]*[(s,1,1) for _,s in key],U=U,z0=z0)


def paint():
    import numpy as np
    from PIL import Image, ImageDraw
    from scipy.interpolate import RBFInterpolator
    from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates, median_filter
    from scipy.spatial.transform import Rotation as Ro
    d=np.load(H+'neutral.npz'); f=np.load(H+'fit.npz'); new,q,c0,z0=f['new'],f['q'],f['c0'],float(f['z0']); tri,uv=d['tri'],d['uv']
    R=Ro.from_euler('zxy',q[1:4]).as_matrix()
    def view(v):
        r=(v-c0)@R.T; s=q[0]*1.6/(1.6+r[:,1]); return np.stack([q[4]+s*r[:,0],q[5]-s*r[:,2]],1)
    fix=RBFInterpolator(view(f['M']),f['U']-view(f['M']),kernel='thin_plate_spline',smoothing=20)
    N=2048
    im=np.asarray(Image.open(ROOT+'Art/Source/Reference/Photos/detective_face.jpg').convert('RGB'),np.float32)/255; lin=im**2.2
    poly=((667,152),(671,128),(690,124),(720,125),(745,123),(758,129),(770,146),(782,160),(793,176),(800,200),(801,235),(799,262),(783,284),(760,301),(722,311),(702,300),(690,282),(678,252),(671,215),(668,185))
    m=Image.new('L',(im.shape[1],im.shape[0])); ImageDraw.Draw(m).polygon(poly,fill=255); mk=np.asarray(m,np.float32)/255
    soft=np.clip(gaussian_filter(mk,3.5)*2-1,0,1)
    # the light taken off it: half of its slow changes, and the wet shine on his temple
    clean=np.stack([np.minimum(lin[...,c],median_filter(lin[...,c],17)*1.18+.004) for c in range(3)],-1)
    shine=np.clip((lin[...,2]/(lin[...,0]+.01)-.62)/.35,0,1)*mk; shine=gaussian_filter(shine,3)[...,None]
    tone=np.array((.50,.40,.345),np.float32)
    def slow(x,s): return gaussian_filter(x*mk,s)/(gaussian_filter(mk,s)+1e-4)
    out=[]
    for c in range(3):
        L=clean[...,c]; b=slow(L,20); out.append(L/(b+.006)*tone[c]*(b/slow(L,70).mean()*0+1))
    flat=np.stack(out,-1)
    red=slow(clean[...,0],16)/ (slow(clean[...,0],60)+.01)
    flat*=np.clip(red,.45,1.5)[...,None]**.55
    flat=np.clip(flat*(1-.35*shine),0,.85)
    Image.fromarray((np.clip(flat,0,1)**(1/2.2)*255*soft[...,None]).astype('uint8')).crop((620,90,860,340)).resize((960,1000),3).save(H+'flat.png')
    # where every texel is on the head
    vn=np.zeros_like(new); T=new[tri]; fn=np.cross(T[:,1]-T[:,0],T[:,2]-T[:,0]); [np.add.at(vn,tri[:,k],fn) for k in range(3)]; vn/=np.linalg.norm(vn,axis=1,keepdims=True)+1e-9
    pos=np.zeros((N,N,3),np.float32); nor=np.zeros((N,N,3),np.float32); has=np.zeros((N,N),bool)
    use=np.where(new[tri][:,:,2].min(1)>z0-.24)[0]
    for t in use:
        a=uv[t]*(N,N); a=np.stack([a[:,0],N-a[:,1]],1); lo=np.maximum(np.floor(a.min(0)).astype(int),0); hi=np.minimum(np.ceil(a.max(0)).astype(int),N-1)
        if (hi<lo).any(): continue
        x,y=np.meshgrid(np.arange(lo[0],hi[0]+1)+.5,np.arange(lo[1],hi[1]+1)+.5); A,B,C=a
        den=(B[1]-C[1])*(A[0]-C[0])+(C[0]-B[0])*(A[1]-C[1])
        if abs(den)<1e-9: continue
        l=((B[1]-C[1])*(x-C[0])+(C[0]-B[0])*(y-C[1]))/den; k=((C[1]-A[1])*(x-C[0])+(A[0]-C[0])*(y-C[1]))/den; n=1-l-k
        ok=(l>-.02)&(k>-.02)&(n>-.02)
        w=np.stack([l,k,n],-1)[ok]; s=(slice(lo[1],hi[1]+1),slice(lo[0],hi[0]+1))
        pos[s][ok]=w@new[tri[t]]; nor[s][ok]=w@vn[tri[t]]; has[s][ok]=True
    P=pos[has]; Nn=nor[has]; Nn/=np.linalg.norm(Nn,axis=1,keepdims=True)+1e-9
    cam=c0-R.T@np.array((0,1.6,0))
    def take(P,Nn):
        p=view(P); p=p+np.clip(fix(p),-12,12)
        to=cam-P; to/=np.linalg.norm(to,axis=1,keepdims=True); face=(Nn*to).sum(1)
        c=[p[:,1],p[:,0]]
        col=np.stack([map_coordinates(flat[...,k],c,order=1) for k in range(3)],-1)
        w=map_coordinates(soft,c,order=1)*np.clip((face-.18)/.35,0,1)*(P[:,1]<-.0)
        return col,w
    col,w=take(P,Nn); mir=(-1,1,1); col2,w2=take(P*mir,Nn*mir)
    src=[p for p in open(H+'skin.txt').read().split('\n') if p][0]
    base=(np.asarray(Image.open(src).convert('RGB'),np.float32)/255)**2.2; b=base[has]
    sel=(w>.9); b=b*(np.median(col[sel],0)/np.median(b[sel],0))
    rest=(1-w)*w2; o=(col*w[:,None]+col2*rest[:,None]+b*((1-w)*(1-w2))[:,None])
    # Under the hair the skin is as dark as the hair.
    scalped=np.clip(scalp(P,z0)/.009+.35,0,1)
    # a dead man's: paler, the colour gone out of it, dark round the eyes already in the picture
    g=o.mean(1,keepdims=True); o=o*.55+g*.45*np.array((1.03,1.,.97))
    o=o*(1-scalped[:,None])+np.array((.016,.012,.009))*scalped[:,None]
    tex=base.copy(); tex[has]=o
    _,(iy,ix)=distance_transform_edt(~has,return_indices=True); grow=(~has)&(distance_transform_edt(~has)<12); tex[grow]=tex[iy[grow],ix[grow]]
    Image.fromarray((np.clip(tex,0,1)**(1/2.2)*255).astype('uint8')).save(H+'skin.png'); print('texels',has.sum(),'from the picture',round(float((w>.5).mean()),3),'mirrored',round(float((rest>.5).mean()),3))


def cards(rng, new, tri, z0):
    """His hair, short and in a mess: narrow cards of strands growing out of the scalp. Points, UVs, normals, quads."""
    import numpy as np
    top = new[:, 2].max()
    covered = scalp(new, z0) > 0.001
    faces = tri[covered[tri].all(1)]
    a, b, c = (new[faces[:, k]] for k in range(3))
    cross = np.cross(b - a, c - a)
    area = np.linalg.norm(cross, axis=1)
    points, uvs, normals, quads = [], [], [], []
    steps = 5
    for f in rng.choice(len(faces), 7000, p=area / area.sum()):
        u, v = rng.random(2)
        if u + v > 1:
            u, v = 1 - u, 1 - v
        root = a[f] + (b[f] - a[f]) * u + (c[f] - a[f]) * v
        n = cross[f] / area[f]
        high = float(np.clip((root[2] - (top - 0.115)) / 0.085, 0, 1))
        ahead = float(np.clip((-0.02 - root[1]) / 0.06, 0, 1))
        # At the hairline it stands up and falls to the sides, off his forehead; a few strands hang into it.
        brow = float(np.clip(1.15 - (root[2] - z0 - 0.088) / 0.030, 0, 1)) * float(np.clip((-0.05 - root[1]) / 0.03, 0, 1))
        stray = rng.random() < 0.07
        if stray:
            brow = 0.0
        long = (0.013 + 0.021 * high) * rng.uniform(0.7, 1.3) * (1 - 0.30 * brow)
        # Forward and to his left on the crown, down at the sides and the back; every lock goes its own way.
        lock = np.sin(root[0] * 210 + 3 * np.sin(root[1] * 95)), np.sin(root[1] * 230 + root[2] * 160)
        flow = np.array(((0.40 + 0.95 * lock[0]) * high, (-0.60 * high - 0.2) * (1 - 1.3 * brow), -0.95 * (1 - high) * (1 - brow) - 0.10 + 0.45 * lock[1] + 0.5 * brow))
        flow -= n * flow.dot(n)
        way = n * (0.42 + 0.60 * high + 0.3 * brow) + flow * 0.95 + rng.normal(0, 0.20, 3)
        way /= np.linalg.norm(way)
        side = np.cross(way, n) + rng.normal(0, 0.35, 3)
        side -= way * side.dot(way)
        side /= np.linalg.norm(side)
        bend = flow * 0.45 - n * 0.35 + np.array((0, 0, -0.35 * ahead * (1 - brow) - 0.12))
        wide = rng.uniform(0.0035, 0.0065)
        first, column = len(points), rng.integers(0, 8)
        for k in range(steps + 1):
            t = k / steps
            p = root - n * 0.0015 + way * long * t + bend * long * t * t
            for s in (-1, 1):
                points.append(p + side * s * wide * (1 - 0.45 * t))
                uvs.append(((column + 0.5 + 0.48 * s) / 8, t))
                normals.append(n * 0.75 + way * 0.35)
        quads += [(first + 2 * k, first + 2 * k + 1, first + 2 * k + 3, first + 2 * k + 2) for k in range(steps)]
    return np.array(points), np.array(uvs), np.array(normals), quads


def strands(rng, folder):
    """The cards' picture: eight tufts of fine hairs side by side, thinning to their tips."""
    import bpy
    import numpy as np
    import make_hanged_man as M
    w, h = 1024, 512
    colour = np.zeros((h, w, 4), np.float32)
    colour[..., :3], colour[..., 3] = (0.115, 0.095, 0.080), 1
    alpha = np.zeros((h, w), np.float32)
    x = np.arange(w)
    for tuft in range(8):
        for _ in range(26):
            at, reach = rng.uniform(10, 118), rng.uniform(0.55, 1.0)
            to, wave, phase = 64 + (at - 64) * rng.uniform(0.2, 0.8), rng.uniform(0, 6), rng.uniform(0, 6)
            shade = rng.uniform(0.55, 1.7)
            for row in range(int(h * reach)):
                t = row / h
                mid = tuft * 128 + at + (to - at) * t ** 1.4 + wave * math.sin(t * 5 + phase)
                thick = 3.4 * (1 - (t / reach) ** 2) + 0.7
                near = np.abs(x[max(0, int(mid) - 6):int(mid) + 8] - mid) < thick
                cut = slice(max(0, int(mid) - 6), max(0, int(mid) - 6) + len(near))
                alpha[row, cut][near] = 1
                colour[row, cut, :3][near] = np.array((0.115, 0.095, 0.080)) * shade * (0.55 + 0.6 * t)
    mask = np.repeat(alpha[..., None], 4, 2)
    mask[..., 3] = 1
    M.write_png(folder + "/{}_hair_diff.png".format(NAME), colour, w, h)
    M.write_png(folder + "/{}_hair_opacity.png".format(NAME), mask, w, h)


def build():
    import shutil
    import bpy
    import numpy as np
    from mathutils import Matrix, Vector
    bpy.ops.wm.read_factory_settings(use_empty=True)
    M, pieces, marks = human(True)
    import blender_kit as K
    skin = next(o for o in pieces if o.name.startswith("Skin"))
    points = [v.co for v in skin.data.vertices]
    shift = Vector((-sum(p.x for p in points) / len(points), -sum(p.y for p in points) / len(points),
                    -min(v.co.z for o in pieces for v in o.data.vertices) - M.HANG_DROP * 0.01))

    # How the head has turned from standing to hanging: the skull moves as one piece.
    d, f = np.load(H + "neutral.npz"), np.load(H + "fit.npz")
    co, new = d["co"], f["new"]
    hung = np.array([p[:] for p in points])
    skull = co[:, 2] > float(f["z0"]) + 0.02
    # Seen from under him the picture's shut mouth curled into a smile: its corners have fallen, and the lip a little.
    corner = f["M"][np.argsort(np.abs(f["U"] - (749, 264)).sum(1))[0]]
    lip = f["M"][np.argsort(np.abs(f["U"] - (719, 273)).sum(1))[0]]
    for at, drop, wide in ((corner, 0.0062, 0.013), (corner * (-1, 1, 1), 0.0062, 0.013), (lip, 0.0020, 0.012)):
        new = new - np.array((0, 0, drop)) * np.exp(-((new - at) ** 2).sum(1) / wide ** 2)[:, None]
    a, b = co[skull] - co[skull].mean(0), hung[skull] - hung[skull].mean(0)
    u, _, vt = np.linalg.svd(a.T @ b)
    turn = (u @ np.diag((1, 1, np.sign(np.linalg.det(u @ vt)))) @ vt).T
    print("HEAD off by", np.abs(a @ turn.T - b).max())
    for v, p in zip(skin.data.vertices, hung + (new - co) @ turn.T):
        v.co = p

    folder = os.path.join(K.MODEL_DIR, NAME)
    textures = os.path.join(folder, "textures")
    shutil.rmtree(textures, ignore_errors=True)
    os.makedirs(textures)
    rng = np.random.default_rng(3300)
    strands(rng, textures)
    shutil.copyfile(H + "skin.png", os.path.join(textures, NAME + "_skin_diff.png"))
    flat = np.tile(np.array([0.5, 0.5, 1.0, 1.0], np.float32), (64, 64, 1))
    for slot in ("skin", "hair"):
        M.write_png(os.path.join(textures, "{}_{}_nor_gl.png".format(NAME, slot)), flat, 64, 64)

    at, uv, normal, quads = cards(rng, new, d["tri"], float(f["z0"]))
    at = (at - co[skull].mean(0)) @ turn.T + hung[skull].mean(0)
    mesh = bpy.data.meshes.new("Hair")
    mesh.from_pydata(at.tolist(), [], quads)
    layer = mesh.uv_layers.new(name=skin.data.uv_layers.active.name)
    for loop in mesh.loops:
        layer.data[loop.index].uv = uv[loop.vertex_index]
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    normal = normal @ turn.T
    mesh.normals_split_custom_set_from_vertices((normal / np.linalg.norm(normal, axis=1, keepdims=True)).tolist())
    material = bpy.data.materials.new("Hair")
    for old in bpy.data.materials:
        if old.name == "Hair" and old != material:
            old.name = "HairOld"
    material.name = "Hair"
    mesh.materials.append(material)
    hair = bpy.data.objects.new("Hair_cards", mesh)
    bpy.context.scene.collection.objects.link(hair)

    for obj in (skin, hair):
        obj.data.transform(Matrix.Translation(shift))
    cut = (marks["neck_low"] + shift).z + 0.01
    head = M.split_head(skin, cut, marks["neck_high"] + shift, marks["head_top"] + shift, 0.15, "Head_baked")
    head.data.polygons.foreach_set("use_smooth", [True] * len(head.data.polygons))
    rope = K.bake(M.noose(M.to_game(marks["neck_low"], shift), M.to_game(marks["neck_high"], shift)), "noose", M.SLOTS)
    top = M.join([head, hair, rope], NAME)
    print("HEAD slots", [m.name for m in top.data.materials], len(top.data.polygons), "faces")
    K.export(top)
    open(os.path.join(folder, "GENERATED"), "w").close()
    look(top, textures)


def look(top, textures):
    """What he looks like from under him, by a white and by a red light: Saved/Head/hung_<n>.png."""
    import bpy
    from mathutils import Vector
    for m in top.data.materials:
        if m.name not in ("Skin", "Hair"):
            continue
        m.use_nodes = True
        m.node_tree.nodes.clear()
        out, bsdf = m.node_tree.nodes.new("ShaderNodeOutputMaterial"), m.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
        m.node_tree.links.new(bsdf.outputs[0], out.inputs[0])
        bsdf.inputs["Roughness"].default_value = 0.55
        image = m.node_tree.nodes.new("ShaderNodeTexImage")
        image.image = bpy.data.images.load("{}/{}_{}_diff.png".format(textures, NAME, m.name.lower()))
        m.node_tree.links.new(image.outputs[0], bsdf.inputs["Base Color"])
        if m.name == "Hair":
            image = m.node_tree.nodes.new("ShaderNodeTexImage")
            image.image = bpy.data.images.load("{}/{}_hair_opacity.png".format(textures, NAME))
            m.node_tree.links.new(image.outputs[0], bsdf.inputs["Alpha"])
    for o in bpy.context.scene.objects:
        o.hide_render = o != top
    scene = bpy.context.scene
    scene.render.engine, scene.cycles.samples, scene.cycles.use_denoising = "CYCLES", 24, True
    scene.render.resolution_x, scene.render.resolution_y = 560, 640
    scene.view_settings.view_transform = "Standard"
    scene.world = bpy.data.worlds.new("dark")
    middle = Vector((0.03, -0.10, -0.73))
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens = 125
    lamp = bpy.data.objects.new("lamp", bpy.data.lights.new("lamp", "AREA"))
    lamp.data.size = 0.3
    for o in (camera, lamp):
        scene.collection.objects.link(o)
        o.constraints.new("TRACK_TO").target = target = bpy.data.objects.get("target") or bpy.data.objects.new("target", None)
    scene.collection.objects.link(target)
    target.location, scene.camera = middle, camera
    for n, (eye, light, colour, power) in enumerate((((0.04, -1.3, -1.28), (0.5, -1.0, -1.1), (1, 1, 1), 14), ((0.04, -1.3, -1.28), (0.5, -0.7, -1.4), (1, 0.03, 0.02), 40),
                                                     ((0.9, -0.9, -1.1), (0.5, -1.0, -1.1), (1, 1, 1), 14))):
        camera.location, lamp.location, lamp.data.color, lamp.data.energy = eye, light, colour, power
        scene.render.filepath = H + "hung_{}.png".format(n)
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    {"dump": dump, "fit": fit, "paint": paint, "build": build}[sys.argv[-1]]()

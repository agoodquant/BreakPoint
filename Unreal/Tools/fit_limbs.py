"""Fit MetaHuman limb and finger geometry to the local tennis rig.

Runs during authoring with Python and NumPy. The game reads only the compact
per-athlete mesh and never needs the editor character, a plugin or Python.
"""
from pathlib import Path
import sys
import struct, numpy as np
def read_limb(path):
    with open(path,'rb') as f:
        def number():
            return struct.unpack('<i', f.read(4))[0]
        def name():
            n=number()
            if not n: return ''
            return f.read(n if n>0 else -n*2).decode('ascii' if n>0 else 'utf-16-le').strip('\0')
        assert number()==1
        bones=[(name(), np.frombuffer(f.read(12),'<f4').copy()) for _ in range(number())]
        parts=[]
        for _ in range(number()):
            label=name()
            n,m=number(),number()
            vs=np.frombuffer(f.read(n*48), np.dtype([('p','<f4',3),('n','<f4',3),('t','<f4',3),('uv','<f4',2),('bone','<i4')])).copy()
            ix=np.frombuffer(f.read(m*4),'<i4').reshape(-1,3).copy()
            parts.append((label,vs,ix))
        assert f.read()==b''
    return bones,parts


BASE=Path(__file__).resolve().parents[1]
PLAYERS=BASE/'Saved'/'Players'

def unit(x):
    return x / np.maximum(np.linalg.norm(x,axis=-1,keepdims=True),1.e-10)

def ease(lo,hi,x):
    u=np.clip((x-lo)/(hi-lo),0.,1.)
    return u*u*(3.-2.*u)

def to_game(v):
    return v[..., [0,2,1]]*np.array([-1.,1.,1.])

def segment(a,b,xaxis):
    y=unit(a-b)
    front=unit(np.cross(xaxis,y))
    right=np.cross(y,front)
    return np.stack([right,y,front])

def rotation(src,dst):
    a,b=unit(src),unit(dst)
    x,y,z=np.cross(a,b)
    k=np.array([[0,-z,y],[z,0,-x],[-y,x,0]])
    return np.eye(3)+k+k@k/(1+np.dot(a,b))

def curl_hand(p,n,bones,names):
    # T = along the palm, I = toward the index finger, N = into the grip.
    # Close the three joints of each finger around the handle. Interpolate
    # the adjacent phalanges at the knuckles so the web doesn't split.
    hand=p.copy()
    normal=n.copy()
    for finger in ('index','middle','ring','pinky','thumb'):
        which=np.flatnonzero([s.startswith(finger+'_') for s in names])
        if not len(which): continue
        origin=np.array([bones[finger+'_0'+str(i)] for i in range(1,4)])
        end=origin[2]+unit(origin[2]-origin[1])*.018
        pivot=np.vstack([origin,end])
        if finger=='thumb':
            # The thumb opposes the curled fingers rather than joining them.
            target=np.array([pivot[0],[.039,.046,.049],[.053,.039,.060],[.069,.028,.061]])
        else:
            target=[pivot[0]]
            adjustment={'index':-.12,'middle':.045,'ring':.02,'pinky':-.07}[finger]
            for i,angle in enumerate([1.34,2.56,3.65]):
                length=np.linalg.norm(pivot[i+1]-pivot[i])
                theta=angle+adjustment
                spread=(.09 if finger=='index' else -.035 if finger=='pinky' else 0.)
                axis=unit(np.array([np.cos(theta),spread,np.sin(theta)]))
                target.append(target[-1]+length*axis)
            target=np.array(target)
        pt=p[which]
        nn=n[which]
        closed=pt.copy()
        detail=nn.copy()
        for i in range(3):
            delta=pivot[i+1]-pivot[i]
            rot=rotation(delta,target[i+1]-target[i])
            local=pt-pivot[i]
            length=local@unit(delta)
            w=ease(-.012 if i==0 else -.009,.012 if i==0 else .009,length)[:,None]
            closed+=w*(target[i]+local@rot.T-closed)
            detail+=w*(nn@rot.T-detail)
        hand[which]=closed
        normal[which]=unit(detail)
    return hand,normal

def bake(slot):
    joints,parts=read_limb(PLAYERS/(slot+'.limbs'))
    skel={name:to_game(p)*.01 for name,p in joints}
    section=max(parts,key=lambda p:len(p[1]))
    _,v,tri=section
    p=to_game(v['p'])*.01
    n=unit(to_game(v['n']))
    uv=v['uv']-[1.,0.]
    # Every local point stores two bone-space descriptions. The lower limb
    # can rotate around the elbow or knee without opening up the section.
    data=np.zeros((len(v),22),np.float32)
    data[:,18:20]=uv
    keep=np.zeros(len(v),bool)
    names=np.array([joints[i][0] for i in v['bone']])
    for suffix,side,arm,leg in [('_r',1,13,7),('_l',-1,10,4)]:
        def point(name):
            return skel[name+suffix]

        for is_arm in (True,False):
            j=arm if is_arm else leg
            a,b,c=[point(k) for k in (['upperarm','lowerarm','hand'] if is_arm else ['thigh','calf','foot'])]
            if is_arm:
                group=('upperarm_', 'lowerarm_', 'wrist_', 'hand_', 'index_',
                       'thumb_', 'middle_', 'ring_', 'pinky_')
            else:
                group=('thigh_', 'calf_')
            selected=[s.endswith(suffix) and s.startswith(group) for s in names]
            ii=np.flatnonzero(selected)
            pt=p[ii]
            nn=n[ii]
            length1,length2=np.linalg.norm(a-b),np.linalg.norm(b-c)
            axis=unit(np.cross(c-b,b-a)) if is_arm else np.array([1.,0.,0.])
            fa,fb=segment(a,b,axis),segment(b,c,axis)
            # Measure blend along the bisector of the neutral joint.
            along=(pt-b)@unit(c-a)
            start=(pt-a)@unit(b-a)/length1
            finish=(pt-b)@unit(c-b)/length2
            proximal=(pt-a)@fa.T
            distal=(pt-b)@fb.T
            proximal[:,1]/=length1
            distal[:,1]/=length2
            na=nn@fa.T
            nb=nn@fb.T
            weight=ease(-.059,.059,along)
            if is_arm:
                # Leave a few centimetres below the seam for skin under the sleeve.
                keep[ii]=start>.315
                width=unit(point('index_01')-point('pinky_01'))
                inward=unit(np.cross((point('middle_01')+point('ring_01'))*.5-c,width))*side
                forward=np.cross(width,inward)*side
                palm=np.stack([forward,width,inward])
                fingers={s[:-2]:(pos-c)@palm.T for s,pos in skel.items() if s.endswith(suffix)}
                coords=(pt-c)@palm.T
                wrist=(pt-c)@unit(c-b)
                use=wrist>-.052
                closed,bent=curl_hand(coords[use],nn[use]@palm.T,fingers,names[ii[use]])
                proximal[use]=distal[use]
                na[use]=nb[use]
                distal[use]=coords[use]
                nb[use]=nn[use]@palm.T
                weight[use]=ease(-.050,.013,wrist[use])
                data[ii[use],12:15]=closed
                data[ii[use],15:18]=bent
                data[ii,21]=j+use.astype(int)
                # Shoulder and forearm muscle volume. Blend into the hand.
                scale=1+.045*(1-ease(.64,.90,finish))
                proximal[:,[0,2]]*=scale[:,None]
                distal[:,[0,2]]*=scale[:,None]
            else:
                keep[ii]=(start>.455)&(finish<.65)
                # Fit the knitted sock and trim the thighs under the shorts.
                scale=1-.42*(1-ease(.45,.68,start))-.27*ease(.405,.64,finish)
                proximal[:,[0,2]]*=scale[:,None]
                distal[:,[0,2]]*=scale[:,None]
                data[ii,21]=j
            data[ii,:3]=proximal
            data[ii,3:6]=na
            data[ii,6:9]=distal
            data[ii,9:12]=nb
            data[ii,20]=weight
    tri=tri[np.all(keep[tri],axis=1)]
    used,indices=np.unique(tri,return_inverse=True)
    verts=data[used]
    assert len(verts)>3000 and np.isfinite(verts).all()
    assert set(verts[:,21].astype(int))=={4,7,10,11,13,14}
    assert np.min(verts[:,20])>=0 and np.max(verts[:,20])<=1
    dest=PLAYERS/(slot+'.skin')
    with dest.open('wb') as out:
        out.write(struct.pack('<4sii',b'BPS2',len(verts),len(tri)*3))
        out.write(verts.astype('<f4').tobytes())
        out.write(indices.astype('<i4').tobytes())
    print(slot,len(verts),'vertices,',len(tri),'triangles,',dest.stat().st_size,'bytes')

if __name__=='__main__':
    for who in sys.argv[1:] or [p.stem for p in sorted(PLAYERS.glob('*.limbs'))]:
        bake(who)

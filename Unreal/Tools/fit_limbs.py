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

def curl_hand(p,n,bones,names,tri):
    # In hand space X runs toward the fingertips, Y along the handle,
    # Z into the palm. Fit the individual phalanges before relaxing the
    # web. The index keeps a small gap above the other three fingers.
    hand=p.copy()
    normal=n.copy()
    for finger in ('index','middle','ring','pinky','thumb'):
        which=np.flatnonzero([s.startswith(finger+'_') for s in names])
        if not len(which): continue
        origin=np.array([bones[finger+'_0'+str(i)] for i in range(1,4)])
        end=origin[2]+unit(origin[2]-origin[1])*.018
        pivot=np.vstack([origin,end])
        if finger=='thumb':
            target=np.array([pivot[0],[.042,.052,.050],[.048,.040,.061],[.057,.026,.065]])
        else:
            x,y,z=pivot[0]
            length=np.linalg.norm(np.diff(pivot,axis=0),axis=1)
            spread={'index':.006,'middle':.0015,'ring':-.001,'pinky':-.004}[finger]
            palm=np.array([.089+.36*(x-.089),.865*y+.002,.004+.44*z])
            knuckle=np.array([.095,y+spread,palm[2]+length[0]*.94])
            knuckle[2]=np.clip(knuckle[2],.042,.053)
            joint=np.array([knuckle[0]-length[1]*.89,y+spread*1.25,.060])
            target=np.array([palm,knuckle,joint,joint+[-.017,spread*.1,-.008]])
        pt=p[which]
        nn=n[which]
        closed=pt.copy()
        detail=nn.copy()
        for i in range(3):
            delta=pivot[i+1]-pivot[i]
            forward=unit(delta)
            rot=rotation(delta,target[i+1]-target[i])
            local=pt-pivot[i]
            length=local@forward
            w=ease(-.026 if i==0 else -.010,.013 if i==0 else .010,length)[:,None]
            delta_length=np.linalg.norm(target[i+1]-target[i])-np.linalg.norm(delta)
            pos=local+np.clip(length/np.linalg.norm(delta),0,1)[:,None]*forward*delta_length
            closed+=w*(target[i]+pos@rot.T-closed)
            detail+=w*(nn@rot.T-detail)
        # Bone origins can be well away from the pads. Register against
        # the skin of the last two links, blending through the joints.
        end_group=np.char.startswith(names[which],finger+'_03')
        mid_group=np.char.startswith(names[which],finger+'_02')
        pad=closed[end_group].mean(axis=0) if end_group.any() else target[3]
        joint=closed[mid_group].mean(axis=0) if mid_group.any() else target[2]
        if finger=='thumb':
            distal=np.array([.046,.026,.058])
            second=np.array([.037,.045,.049])
        else:
            fan={'index':.053,'middle':.030,'ring':.009,'pinky':-.010}[finger]
            distal=np.array([.061 if finger!='pinky' else .066,fan,.055])
            second=np.array([.085,fan-.002,.050])
        distance=np.linalg.norm(pt-pivot[0],axis=1)[:,None]
        s1=np.linalg.norm(pivot[1]-pivot[0])
        s2=np.linalg.norm(pivot[2]-pivot[0])
        mid=ease(.015,s1+.006,distance)
        tip=ease(s1+.002,s2+.009,distance)
        closed+=mid*((second-joint)*(1-tip)+(distal-pad)*tip)
        hand[which]=closed
        normal[which]=unit(detail)
    return settle_grip(p,n,hand,normal,tri)


def settle_grip(p,n,h,nn,tri):
    """Fit the overgrip and distribute strain at the knuckles, once at bake time."""
    # UV seams share positions. Constrain each physical edge exactly once.
    fixed,weld=np.unique(p,axis=0,return_inverse=True)
    weld=weld.reshape(-1)
    tri=weld[tri]
    pairs=np.column_stack((tri.ravel(),np.roll(tri,1,axis=1).ravel()))
    a,b=np.unique(np.sort(pairs,axis=1),axis=0).T
    def scatter(i,vec):
        return np.stack([np.bincount(i,q,minlength=len(fixed)) for q in vec.T],axis=1)
    weight=np.maximum(np.bincount(weld),1)[:,None]
    x=scatter(weld,h)/weight
    length=np.linalg.norm(fixed[a]-fixed[b],axis=1)
    # Same center as GripPose::Handle in the game. Start a little
    # inside the wrap, so that each finger makes a patch of contact.
    c=np.array([.067,.019,.034])
    r=(x-c)*[1.,0.,1.]
    x-=unit(r)*.0018*(1-ease(.019,.029,np.linalg.norm(r,axis=1)))[:,None]
    count=np.maximum(1,np.bincount(np.concatenate((a,b)),minlength=len(x)))[:,None]
    def distribute(f):
        return (scatter(a,f[b])+scatter(b,f[a]))/count
    # Anchor the wrist through the forearm seam. Soften jumps between
    # neighboring bone groups without shrinking the entire hand.
    anchor=ease(.001,.027,fixed[:,0]+.34*fixed[:,2])[:,None]
    for _ in range(7):
        x+=.59*(distribute(x)-x)*anchor*(count>1)
    rest=x.copy()
    # Alternately limit stretch along the skin and project fingertips
    # clear of the 17.2 mm grip, with 0.15 mm allowed for padding.
    for iteration in range(44):
        off=x[b]-x[a]
        dist=np.linalg.norm(off,axis=1)
        error=dist-np.clip(dist,length*.91,length*1.06)
        change=off*(error/np.maximum(dist,1.e-9))[:,None]
        x+=1.02*(scatter(a,change)-scatter(b,change))/count+.011*(rest-x)
        if iteration%2==0:
            lap=distribute(x)-x
            x+=.33*lap*ease(.00010,.0023,np.linalg.norm(lap,axis=1))[:,None]*(count>1)
        r=(x-c)*[1.,0.,1.]
        x+=unit(r)*np.maximum(.01705-np.linalg.norm(r,axis=1),0.)[:,None]
    # Transport detail from the phalanges and add the curvature of the
    # solved surface. The left and right wrist bases have opposite parity.
    def normal_at(points):
        i,j,k=tri.T
        perp=np.cross(points[j]-points[i],points[k]-points[i])
        return unit(scatter(i,perp)+scatter(j,perp)+scatter(k,perp))
    orientation=np.sign(np.sum(normal_at(fixed)[weld]*n))
    surf=normal_at(x)*orientation
    blend=ease(.015,.050,np.linalg.norm(p,axis=1))[:,None]
    nf=unit(nn+(surf[weld]-nn)*blend*.29)
    return p+(x[weld]-p)*anchor[weld],nf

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
                in_hand=np.full(len(p),-1)
                in_hand[ii[use]]=np.arange(np.sum(use))
                faces=in_hand[tri]
                hand_faces=faces[(faces>=0).all(axis=1)]
                closed,bent=curl_hand(coords[use],nn[use]@palm.T,fingers,names[ii[use]],hand_faces)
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

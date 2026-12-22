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

# The index rests higher on the bevel. The shorter little finger does
# less of the wrapping, and the thumb lies across the curled middle pad.
# Offsets and pad centres are in the wrist's local frame in metres.
# Each row holds the first knuckle offset, second pad, fingertip pad.
grasp={
    'index': (.0012, (.088,.052,.046), (.0655,.055,.056)),
    'middle':(.0005, (.083,.0265,.053),(.0595,.029,.055)),
    'ring': (-.00015,(.085,.006,.0515),(.062,.009,.055)),
    'pinky':(-.0023, (.087,-.013,.045),(.069,-.010,.0565)),
    'thumb':(0.,     (.036,.047,.05),  (.044,.038,.064))
}


def clear_wrap(x,centre):
    # The 17.2 mm overgrip yields by 0.15 mm under pressure.
    radial=(x-centre)*[1.,0.,1.]
    x+=unit(radial)*np.maximum(.01705-np.linalg.norm(radial,axis=1),0.)[:,None]


def oppose_thumb(p,names,hand,normal):
    # Oppose the thumb across the upper bevel, keeping the tip above
    # the middle finger. Turn the links together around the proximal
    # pad before the skin solve so the crease at the knuckle can relax.
    thumb=np.char.startswith(names,'thumb_')
    if thumb.any():
        active=ease(.018,.052,p[thumb,0]+.24*p[thumb,2])[:,None]
        pivot=np.array([.038,.048,.053])
        c,s=np.cos(.28),np.sin(.28)
        turn=np.array([[c,0,-s],[0,1,0],[s,0,c]])
        shift=np.array([.0066,.0034,-.0073])
        v=hand[thumb]-pivot
        hand[thumb]+=active*(v@turn.T+shift-v)
        normal[thumb]=unit(normal[thumb]+active*(normal[thumb]@turn.T-normal[thumb]))


def separate_pads(x,names,weld,centre,spread):
    """Resolve neighbouring finger pads in the closed hand, including UV splits."""
    digits=[np.unique(weld[np.char.startswith(names,name+'_')]) for name in grasp]
    constraints=[]
    for high,low,direction in [(0,1,(0,1,0)),(1,2,(0,1,0)),(2,3,(0,1,0)),
                               (4,1,(-.72,.47,.49)),(4,0,(-.74,-.49,.48))]:
        # Compare the edges of nearby pads along a shared normal.
        # Keep the thumb oblique to the fingers it crosses.
        a,b=digits[high],digits[low]
        delta=x[a,None]-x[b]
        axis=unit(np.array(direction,dtype=float))
        along=delta@axis
        side=np.linalg.norm(delta-along[...,None]*axis,axis=2)
        i,j=np.nonzero((side<.005)&(along<.004)&(along>-.007))
        if len(i):
            # Allow a small curved space at the sides of each pad.
            gap=.00074-.00023*np.square(side[i,j]*1000.)
            constraints.append((a[i],b[j],gap,axis))
    for _ in range(10):
        move=np.zeros_like(x)
        for a,b,gap,axis in constraints:
            error=np.maximum(0.,gap-(x[a]-x[b])@axis)
            up=np.zeros(len(x))
            down=np.zeros(len(x))
            np.maximum.at(up,a,error)
            np.maximum.at(down,b,error)
            move+=(up-down)[:,None]*axis
        if np.max(np.abs(move))<.00003:
            break
        x+=.28*move+.21*spread(move)
        clear_wrap(x,centre)


def curl_hand(p,n,bones,names,tri):
    # In hand space X runs toward the fingertips, Y along the handle,
    # Z into the palm. Fit the individual phalanges before relaxing the
    # web. The index keeps a small gap above the other three fingers.
    hand=p.copy()
    normal=n.copy()
    for finger in grasp:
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
            knuckle=np.array([.095+grasp[finger][0],y+spread,palm[2]+length[0]*.94])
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
        _,second,distal=grasp[finger]
        distance=np.linalg.norm(pt-pivot[0],axis=1)[:,None]
        s1=np.linalg.norm(pivot[1]-pivot[0])
        s2=np.linalg.norm(pivot[2]-pivot[0])
        mid=ease(.015,s1+.006,distance)
        tip=ease(s1+.002,s2+.009,distance)
        closed+=mid*((second-joint)*(1-tip)+(distal-pad)*tip)
        hand[which]=closed
        normal[which]=unit(detail)
    oppose_thumb(p,names,hand,normal)
    return settle_grip(p,n,hand,normal,tri,names)


def settle_grip(p,n,h,nn,tri,names):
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
        clear_wrap(x,c)
    separate_pads(x,names,weld,c,distribute)
    # Compression against the handle can fold the thumb web on itself.
    # Relax sharp folds locally and keep the contact patch on the wrap.
    thumb=np.zeros((len(x),1))
    thumb[weld[np.char.startswith(names,'thumb_')]]=1.
    for _ in range(3):
        thumb+=.4*(distribute(thumb)-thumb)
    for _ in range(10):
        lap=distribute(x)-x
        crease=ease(.00010,.00082,np.linalg.norm(lap,axis=1))[:,None]
        x+=.42*lap*crease*thumb*(count>1)
        clear_wrap(x,c)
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

def finger_weights(points,names,triangles):
    """Guide-hand extension about each knuckle, in index-to-little order.

    Keep the fingertips rigid. Ease into the web over actual mesh edges
    so neighbouring fingers can pass close without sharing their weights.
    Weld UV splits first and send the same weights to both copies.
    """
    sites,weld=np.unique(points,axis=0,return_inverse=True)
    weld=weld.reshape(-1)
    faces=weld[triangles]
    edges=np.column_stack((faces.ravel(),np.roll(faces,1,axis=1).ravel()))
    a,b=np.unique(np.sort(edges,axis=1),axis=0).T
    a,b=np.r_[a,b],np.r_[b,a]
    distances=np.linalg.norm(sites[a]-sites[b],axis=1)
    links=1./np.maximum(.001,distances)
    count=len(sites)
    total=np.maximum(1.,np.bincount(a,links,minlength=count))
    copies=np.bincount(weld,minlength=count)
    reach=sites[:,0]
    lever=ease(.063,.113,reach)
    tip=ease(.076,.122,reach)
    weights=[]
    for digit in ('index','middle','ring','pinky'):
        joint=np.char.startswith(names,digit+'_0')
        control=lever*np.bincount(weld,joint.astype(float),minlength=count)/copies
        for _ in range(36):
            smooth=np.bincount(a,links*control[b],minlength=count)/total
            control=smooth+tip*(control-smooth)
        weights.append(control[weld])
    # The crease between index and middle travels as one surface.
    # Blend in the palm's transverse coordinate until the fingers have
    # separated, then follow each joint all the way to the nail.
    across=np.clip(.5+10.*(points[:,1]-.036),0.,1.)
    common=(weights[0]+weights[1])*across
    shift=(common-weights[0])*(1.-ease(.098,.128,points[:,0]))
    weights[0]+=shift
    weights[1]-=shift
    # Quantize the cumulative weights to leave the rest on the palm.
    bands=np.cumsum(np.stack(weights,axis=1),axis=1)
    levels=np.rint(255.*np.clip(bands,0.,1.)).astype(int)
    result=np.diff(levels,axis=1,prepend=0)
    assert result.min()>=0 and result.sum(axis=1).max()<=255
    assert np.all(result.max(axis=0)==255)
    return result.astype(np.uint8)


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
    left=verts[:,21]==11
    remap=np.cumsum(left)-1
    faces=indices.reshape((-1,3))
    hand=remap[faces[left[faces].all(axis=1)]]
    control=finger_weights(verts[left,6:9],names[used][left],hand)
    dest=PLAYERS/(slot+'.skin')
    with dest.open('wb') as out:
        out.write(struct.pack('<4sii',b'BPS3',len(verts),len(tri)*3))
        out.write(verts.astype('<f4').tobytes())
        out.write(indices.astype('<i4').tobytes())
        out.write(control.tobytes())
    print(slot,len(verts),'vertices,',len(tri),'triangles,',dest.stat().st_size,'bytes')

if __name__=='__main__':
    for who in sys.argv[1:] or [p.stem for p in sorted(PLAYERS.glob('*.limbs'))]:
        bake(who)

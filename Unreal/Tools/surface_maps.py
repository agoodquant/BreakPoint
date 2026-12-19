"""Bake court wear, drag marks, mowing patterns and net thread coverage.

Run with the same NumPy environment used to fit the tennis players. All source
coordinates are metres. The packed RGB textures are used in the Windows cook.
"""
from pathlib import Path
import struct
import zlib
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'Saved' / 'CourtWorkshop'
OUT.mkdir(exist_ok=True, parents=True)
rng = np.random.default_rng(3411)

def png(name, color):
    def chunk(tag, data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    plane=np.ascontiguousarray(np.clip(color,0,255).astype(np.uint8))
    h,w,c=plane.shape
    assert c==3
    header=struct.pack('>2I5B',w,h,8,2,0,0,0)
    lines=np.empty((h,1+3*w),dtype=np.uint8)
    lines[:,0]=0
    lines[:,1:]=plane.reshape(h,3*w)
    data=chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(lines,4))+chunk(b'IEND',b'')
    (OUT/(name+'.png')).write_bytes(b'\x89PNG\r\n\x1a\n'+data)
    print(name,w,h,len(data),flush=True)

W,H=2048,4096
u=(np.arange(W,dtype='float32')+.5)/W
v=(np.arange(H,dtype='float32')+.5)/H
x=(u[None,:]-.5)*23.9
y=(v[:,None]-.5)*37.8
ax,ay=np.abs(x),np.abs(y)
lines=(ax<5.485)&(ay<11.885)
def noise(n,m=None):
    if m is None: m=int(n*1.58)
    grid=rng.standard_normal((m+1,n+1),dtype=np.float32)
    px,py=u*n,v*m
    i,j=px.astype('int32'),py.astype('int32')
    s,t=(px-i).astype('float32'),(py-j).astype('float32')
    s=s*s*(3-2*s)
    t=t*t*(3-2*t)
    a=grid[:,i]*(1-s)+grid[:,i+1]*s
    return a[j,:]*(1-t[:,None])+a[j+1,:]*t[:,None]

def flecks(scale):
    return scale*rng.standard_normal((H,W),dtype=np.float32)

def shoes():
    # A score of courtside marks, plus streaks following lateral movement
    # behind the baseline. A herringbone tread shows up on replay.
    traces=np.zeros((H,W),dtype=np.float32)
    for _ in range(3050):
        sx=rng.normal(0,3.14)
        sy=rng.normal(12.70,1.22)*rng.choice([-1,1])
        if rng.random()<.25: sy=rng.uniform(-11,11)
        if abs(sx)>10.4 or abs(sy)>17: continue
        radius=min(.72,rng.exponential(.127)+.074)
        i,j=int(W*(sx/23.9+.5)),int(H*(sy/37.8+.5))
        a,b=slice(i-78,i+78),slice(j-90,j+90)
        angle=rng.normal(0,.59)
        c,s=np.cos(angle),np.sin(angle)
        dx,dy=x[:,a]-sx,y[b,:]-sy
        t=(dx*c+dy*s)/radius
        d=dy*c-dx*s+rng.uniform(-.048,.048)*t*t
        line=np.exp(-2*t**2-(d/.043)**4)
        trace=line*(.78+.22*np.cos(np.abs(d)*272+111*t*radius))
        traces[b,a]+=rng.uniform(-.94,.46)*trace
    return np.clip(traces,-1.4,.8)

def colors(name,inside,outside,field):
    rgb=np.where(lines[:,:,None],np.float32(inside),np.float32(outside))
    rgb*=field[:,:,None]
    png(name,rgb)

def hard(traces,traffic):
    acrylic=1+flecks(.021)+.008*noise(7)+.011*noise(29)+.011*noise(105)
    acrylic+=.040*traces+traffic*(.087+.025*noise(38))
    acrylic-=.13*(ay/18.9)**8+.12*(ax/11.95)**7
    colors('CentreCourt',(44,93,143),(30,66,77),acrylic)

def clay(traces,traffic):
    from solana_clay import clay_tracks
    # Low-contrast passes of the drag mat run the length of the apron.
    # Keep the same bed of crushed brick on both sides of every line.
    ripples=np.sin(71*y+1.6*np.cos(x*.6)+.47*noise(21))
    grooming=.36*np.cos(x*10.9+.67*np.cos(y*.642))+.32*noise(136,8)+.24*ripples
    bed=1+flecks(.052)+.026*noise(9)+.013*noise(68)+.023*noise(161)
    bed+=.024*grooming*(1-traffic)
    bed+=.093*traces+.011*traffic+.043*traffic*noise(17)
    bed-=.068*(ax/11.95)**4+.052*(ay/18.9)**6
    margin=np.minimum(np.abs(ax-4.09),np.minimum(np.abs(ay-11.835),np.abs(ay-6.375)))
    bed+=.046*np.exp(-margin*10)*lines
    tracks=clay_tracks(x,y)
    # Freshly displaced powder is paler and less saturated. Crushed
    # material underneath reads darker along the grooved path of a slide.
    rgb=bed[:,:,None]*np.float32([168,79,46])
    rgb+=tracks[:,:,None]*np.float32([167,143,132])
    png('Terre',rgb)

def grass(traces,traffic):
    # Mowing direction and worn patches result in separate light and colour
    # variation. Exposed soil is concentrated in the two main sliding zones.
    stripes=np.tanh(36*np.sin(np.pi*(y+.152)/1.416))
    variance=noise(21)
    base=1+.051*stripes+.024*variance+.018*noise(80)+.024*noise(258)+flecks(.041)
    grass=np.where(lines[:,:,None],np.float32([76,123,68]),np.float32([56,96,60]))
    grass*=base[:,:,None]
    wear=traffic*(.85+.19*noise(74)+.39*variance)+np.exp(-((ay-11.97)/.32)**2-(x/4.72)**4)*.81
    wear+=traffic*(.14*noise(257)-.42*traces)+.065*flecks(1)
    wear*=1-.66*np.exp(-(x/.41)**2)
    soil=np.float32([168,128,78])*(base+flecks(.068))[:,:,None]
    grass+=(soil-grass)*np.clip((wear-.26)*.7,0,1)[:,:,None]
    png('Garden',grass)

def grain(name,kind):
    h=512
    a=rng.standard_normal((h,h),dtype=np.float32)
    b=rng.standard_normal((h,h),dtype=np.float32)
    if kind=='grass':
        a=.8*a+.2*b
        for k in range(1,12):
            a=a+.21*np.roll(b,[k,k//4],axis=(0,1))
    if kind=='clay':
        a=.50*a+.5*(b+np.roll(b,1,axis=1)+np.roll(b,1,axis=0))
    slope={'acrylic':.048,'clay':.127,'grass':.194}[kind]
    d1=np.roll(a,1,axis=0)-np.roll(a,-1,axis=0)
    d2=np.roll(a,1,axis=1)-np.roll(a,-1,axis=1)
    normal=np.stack([slope*d1,slope*d2,np.ones_like(a)],axis=-1)
    normal/=np.sqrt(np.sum(normal**2,axis=-1,keepdims=True))
    png(name,128+127*normal)

def twine():
    v,u=np.mgrid[:128,:128]
    mask=np.minimum(np.abs(v-63.5),np.abs(u-63.5))
    wires=np.clip((14.5-mask)*.22,0,1)
    png('NetThread',np.stack([wires*236+14]*3,axis=-1))

if __name__=='__main__':
    traffic=np.exp(-((ay-12.5)/1.3)**2-(x/5.1)**4)
    traces=shoes()
    hard(traces,traffic)
    clay(traces,traffic)
    grass(traces,traffic)
    grain('CourtPebble','acrylic')
    grain('ClayGrain','clay')
    grain('GrassBlade','grass')
    twine()

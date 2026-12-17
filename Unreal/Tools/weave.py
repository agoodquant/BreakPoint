"""Generate the Harbour Club textile, net coverage and playing surface from scratch.
Run with Blender's Python (NumPy required). All distances are in metres.
"""
from pathlib import Path
import struct
import zlib
import numpy as np

rng = np.random.default_rng(227)
def save(name, pixels):
    def chunk(tag, data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    h,w = pixels.shape
    plane = np.clip(pixels,0,255).astype('uint8')
    header = struct.pack('>2I5B',w,h,8,2,0,0,0)
    scanlines = b''.join(b'\0'+row.repeat(3).tobytes() for row in plane)
    Path(__file__).with_name(name+'.png').write_bytes(
        b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(scanlines,8))+chunk(b'IEND',b''))

# One cell of the weave. Mip filtering integrates the projected area of
# the dark threads even when the thread width falls below one pixel.
y,x = np.mgrid[:128,:128]
wire = lambda a: np.clip(12.5-np.abs(a-63.5),0,1)
save('CordCoverage',255*np.maximum(wire(x),wire(y)))

y,x = np.mgrid[:512,:512]
w = np.pi*2/512
rib = np.cos(55*x*w+1.3*np.sin(76*y*w))
pique = np.cos(76*y*w)*np.cos(27*x*w)
save('Pique',202+24*rib+16*pique+9*np.sin(w*(y*4+x))+rng.normal(0,6,x.shape))

# Court-scale acrylic mottling plus individual sliding shoe marks.
n=2048
xx = (np.arange(n,dtype='float32')+.5)/n
x = (xx[None,:]-.5)*23.9
y = (xx[:,None]-.5)*37.8
def noise(k):
    t=xx*k
    a=t.astype(int)
    u=t-a
    u=u*u*(3-2*u)
    v=rng.standard_normal((k+1,k+1),dtype=np.float32)
    h=v[:,a]*(1-u)+v[:,a+1]*u
    return h[a,:]*(1-u[:,None])+h[a+1,:]*u[:,None]
traffic = np.exp(-((np.abs(y)-12.6)/1.09)**2-(x/5.6)**4)
field=199+3*noise(11)+3*noise(45)+2*noise(180)+rng.normal(0,6,(n,n))
field+=traffic*(16+5*noise(73))
field-=16*(np.abs(x)/12)**4 + 19*(np.abs(y)/19)**6
for _ in range(3300):
    sx,sy = rng.normal(0,3.1), rng.normal(12.65,1.12)*rng.choice([-1,1])
    if rng.random()<.24: sy=rng.uniform(-11,11)
    if abs(sx)>10: continue
    radius = rng.uniform(.12,.41)
    i=int(n*(sx/23.9+.5))
    j=int(n*(sy/37.8+.5))
    a,b=slice(i-40,i+40),slice(j-25,j+25)
    angle=rng.normal(0,.55)
    c,s=np.cos(angle),np.sin(angle)
    dx,dy=x[:,a]-sx,y[b,:]-sy
    t=(dx*c+dy*s)/radius
    d=dy*c-dx*s+.032*t*t
    trace=np.exp(-2*t**2-(d/.026)**2)
    field[b,a]+=rng.uniform(-21,6)*trace*(.6+.4*np.cos(d*231))
save('Baseline',field)

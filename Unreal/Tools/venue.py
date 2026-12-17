"""Run on Art/Court-One.blend with Blender 4.5. Geometry uses metres, Z up."""
import bpy
import math
import random
import struct
import sys
from collections import defaultdict
from mathutils import Vector
from pathlib import Path

root = Path(__file__).resolve().parents[1]
out = root/'Content'/'Match'
out.mkdir(parents=True,exist_ok=True)
scene = bpy.context.scene
pavilion='--pavilion' in sys.argv
rig=next((o for o in scene.objects if o.type=='ARMATURE'),None)
if not pavilion and rig is None:
    raise RuntimeError('Open Court-One.blend to export the original rig.')
for obj in scene.objects:
    if obj != rig and obj.parent != rig:
        obj.hide_render = True
rng = random.Random(42)
batch = defaultdict(lambda: ([], []))
navy, cyan, steel, tape = '10243b','4de0bd','9aafbd','f0f2e9'
def solid(col, points, faces):
    v, f = batch[col]
    start = len(v)
    v.extend(points)
    f.extend(tuple(start+i for i in face) for face in faces)

def box(col,x,y,z,w,d,h):
    if pavilion:
        # Keep hard edges on architecture and chair panels. A shared corner
        # incorrectly interpolates lighting across the length of a wall.
        p=[(x+a*w*.5,y+b*d*.5,z+c*h*.5) for c in (-1,1)
           for a,b in [(-1,-1),(1,-1),(1,1),(-1,1)]]
        for face in [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]:
            solid(col,[p[i] for i in face],[(0,1,2,3)])
        return
    solid(col,[(x+a*w*.5,y+b*d*.5,z+c*h*.5)
               for c in (-1,1) for a,b in [(-1,-1),(1,-1),(1,1),(-1,1)]],
          [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)])

def rail(col,a,b,width,n=6):
    a,b = Vector(a),Vector(b)
    v = (b-a).normalized()
    u = v.orthogonal().normalized()
    w = v.cross(u)
    points = [p+width*.5*(math.cos(i*math.tau/n)*u+math.sin(i*math.tau/n)*w)
              for p in (a,b) for i in range(n)]
    solid(col,points,[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]+
            [tuple(reversed(range(n))), tuple(range(n,2*n))])

def oval(col,x,y,z,a,b,c):
    ring = 7
    levels = [(-1,.12),(-.61,.85),(.3,1),(.8,.72),(1,.18)]
    solid(col,[(x+a*scale*math.cos(i*math.tau/ring),y+b*scale*math.sin(i*math.tau/ring),z+c*h)
               for h,scale in levels for i in range(ring)],
          [(j*ring+i,j*ring+(i+1)%ring,(j+1)*ring+(i+1)%ring,(j+1)*ring+i)
           for i in range(ring) for j in range(4)]+[tuple(range(4*ring,5*ring))])

def stripe(x,y,w,d):
    box(tape,x,y,.002,w,d,.004)

box('247971',0,0,-.11,23.9,37.8,.20)
box('2061a3',0,0,-.009,10.97,23.77,.018)
for s in (-1,1):
    stripe(s*5.46,0,.05,23.57)
    stripe(s*4.09,0,.05,23.57)
    stripe(0,s*11.835,10.97,.1)
    stripe(0,s*6.375,8.13,.05)
    stripe(0,s*11.735,.05,.1)
stripe(0,0,.05,12.7)
# Net cables sag at the centre strap. Only the white headband casts a broad shadow.
for s in (-1,1):
    rail(navy,(s*6.39,0,0),(s*6.39,0,1.12),.115,12)
    rail(steel,(s*6.39,0,1.12),(s*6.39,0,1.14),.117,12)
def net(x):
    return .914+.155*x*x/40.83
for x in range(-127,128):
    rail('182532',(x*.05,0,.026),(x*.05,0,net(x*.05)),.003,4)
for j in range(40):
    a,b = (j-20)*.3195,(j-19)*.3195
    for k in range(1,19):
        rail('182532',(a,0,net(a)*k/19),(b,0,net(b)*k/19),.003,4)
    rail(tape,(a,0,net(a)-.025),(b,0,net(b)-.025),.068,6)
box(tape,0,0,.456,.05,.036,.912)

# Padded boards and low brick plinth, steel cap and mint reveal
for side in (True,False):
    for s in (-1,1):
        def slab(r,t,z,w,d,h,c):
            if side: box(c,r*s,t,z,d,w,h)
            else: box(c,t,r*s,z,w,d,h)
        def post(r,t,z0,z1,d,c):
            x,y=(s*r,t) if side else (t,s*r)
            rail(c,(x,y,z0),(x,y,z1),d)
        distance = 11.85 if side else 18.85
        length = 38 if side else 23.7
        slab(distance+.12,0,1.28,length,.24,2.58,navy)
        slab(distance-.003,0,.18,length,.02,.024,cyan)
        slab(distance,0,2.49,length,.07,.09,'325774')
        slab(distance,0,2.59,length,.15,.05,steel)
        for j in range(-int(length/4),int(length/4)+1):
            slab(distance-.01,j*2,1.28,.015,.014,2.36,'192f4a')
        slab(distance+10.3,0,3.7,length+22,.44,7.4,navy)
        for row in range(10):
            r = distance+1.2+row*.85
            h = 2.24+row*.41
            span = length+(0 if side else 2.8+row*1.7)
            slab(r,0,h-.34,span,.87,.68,'37475a')
            slab(r-.415,0,h-.03,span,.035,.05,steel)
            if pavilion:
                for aisle in range(-3,4):
                    u=8.40*aisle+.30
                    if abs(u)>span*.5-.37: continue
                    slab(r+.216,u,h+.10,1.12,.43,.2,'3c4957')
                    slab(r+.02,u,h+.202,1.10,.045,.009,'b6c4cc')
                    slab(r-.41,u,h+.001,1.1,.045,.009,'b6c4cc')
                    if row in (0,3,6):
                        for edge in (-.51,.51):
                            def at(o):
                                return (s*(r+o),u+edge,h+1.+o*.41/.85) if side else (u+edge,s*(r+o),h+1.+o*.41/.85)
                            post(r,u+edge,h,h+1.,.034,steel)
                            rail(steel,at(-.15),at(2.46),.041)
            for i in range(-int(span/1.22),int(span/1.22)+1):
                t = .60*i
                if i%14 in (0,1): continue
                col = rng.choice(('235179','184367','24537c','21567c','1d425d'))
                if pavilion:
                    slab(r+.218,t,h+.659,.496,.07,.544,col)
                    slab(r+.219,t,h+.923,.464,.073,.061,col)
                    slab(r,t,h+.376,.494,.445,.092,col)
                    slab(r+.06,t,h+.143,.066,.071,.33,'1b2635')
                    slab(r-.005,t+.282,h+.549,.052,.38,.042,'1c2835')
                    continue
                slab(r+.205,t,h+.51,.49,.075,.58,col)
                slab(r,t,h+.245,.49,.44,.072,col)
                if rng.random()<.37: continue
                # Small crowd silhouettes in staggered rows
                top = rng.choice(('d5c8ac','45749b','213452','eeeeef','a7b8bf','cf6243','213452','356f7a'))
                skin = rng.choice(('ba8261','754632','e0a580','cc9471'))
                height = h+rng.uniform(.77,.91)
                def person(dr,dt,z,w,d,h,c):
                    if side: oval(c,s*(r+dr),t+dt,z,d,w,h)
                    else: oval(c,t+dt,s*(r+dr),z,w,d,h)
                person(0,0,height-.255,.21,.137,.31,top)
                for arm in [-.19,.19]:
                    person(-.065,arm,height-.242,.062,.083,.204,top)
                    person(-.17,arm,height-.395,.059,.135,.068,skin)
                person(-.063,0,height+.097,.104,.12,.146,skin)
                hair=rng.choice(('33282a','594236','c2a488','241d1b'))
                person(-.041,0,height+.165,.113,.125,.092,hair)
                if rng.random()<.24: person(-.117,0,height+.176,.124,.175,.037,tape)
                slab(r-.134,t,h+.35,.32,.342,.15,navy)
        slab(distance+9.7,0,6.16,length+16,.4,1.03,navy)
        for j in range(-2,3):
            post(distance+8.8,j*length/5,6.1,10.6,.23,steel)
        slab(distance+6.6,0,10.6,length+14,5.5,.19,'e6e5df')
        slab(distance+3.85,0,10.54,length+14,.08,.25,'2f556b')
        slab(distance+3.8,0,10.52,length+14,.03,.035,cyan)
        if pavilion:
            # Structural frames behind each array of LED floodlights.
            for bank in range(-3,4):
                x=4.9*bank
                for a in [-1.25,1.25]:
                    post(distance+3.914,x+a,10.11,10.57,.061,steel)
                slab(distance+3.92,x,10.148,2.99,.183,.584,'152636')
                for z in (9.858,10.113,10.426):
                    slab(distance+3.793,x,z,2.974,.04,.021,steel)

# Equipment, courtside seating and shaded changeover stations
for s in (-1,1):
    for t in (-1,1):
        rail(steel,(7.33+t*.58,s*.55,0),(7.33+t*.34,s*.35,1.95),.058)
for i in range(6): box(steel,6.75+i*.041,0,.25+i*.282,.115,.88,.046)
box(navy,7.33,0,2,.89,.93,.24)
box(navy,7.73,0,2.32,.11,.88,.61)

def lettering(text,x,y,z,size,col,yaw=0):
    font = bpy.data.curves.new('Lettering','FONT')
    font.body, font.size, font.space_character = text,size,1.14
    font.align_x = font.align_y = 'CENTER'
    font.extrude=.009
    font.offset=size*.009
    obj = bpy.data.objects.new('Board',font)
    scene.collection.objects.link(obj)
    obj.location=(x,y,z)
    obj.rotation_euler=(math.pi/2,0,yaw)
    bpy.context.view_layer.update()
    mesh = obj.to_mesh()
    solid(col,[obj.matrix_world@v.co for v in mesh.vertices],[p.vertices[:] for p in mesh.polygons])
    obj.to_mesh_clear()
    bpy.data.objects.remove(obj,do_unlink=True)
sys.path.insert(0,str(Path(__file__).parent))
import courtside
courtside.build(box,rail,oval,solid,lettering)
for s in (-1,1):
    yaw=0 if s==1 else math.pi
    if not pavilion:
        lettering('HARBOUR   CLUB',.46*s,18.787*s,1.373,.694,tape,yaw)
        for u in range(3):
            rail(cyan,((-3.63+u*.207)*s,18.791*s,1.127),((-3.32+u*.207)*s,18.791*s,1.623),.117)
    for k in (-1,1):
        # Original court marks, including a ring around the winged ball.
        x=k*7.85
        if s*k==1:
            lettering('ORBIT',x+.362*s,18.784*s,1.352,.712,tape,yaw)
            x-=.969*s
            oval('f5a154',x,18.82*s,1.361,.271,.078,.271)
            for j in range(26):
                def loop(k):
                    a=k*math.tau/26
                    return x+.461*math.cos(a),18.70*s,1.361+.13*math.sin(a)+.179*math.cos(a)
                rail(tape,loop(j),loop(j+1),.033)
        else:
            # Leave a clear space for the live serve-speed board.
            lettering('km/h',x+.937*s,18.697*s,1.49,.418,tape,yaw)
            lettering('S E R V E',x,18.694*s,.862,.331,cyan,yaw)
        lettering('BREAK  POINT',11.791*s,k*10,1.34,.824,tape,-s*math.pi/2)
        lettering('NORTHLINE',11.791*s,k*15.95,1.38,.675,cyan,-s*math.pi/2)
        lettering('ORBIT',11.791*s,k*3.887,1.28,.799,tape,-s*math.pi/2)
        for i in range(2):
            box(steel,11.773*s,7.086*k+i*.081,1.305,.037,.039,1.757)
    # Padded lower fascia and kickplate.
    for d in (-1,1):
        box('0a182b',0,18.821*s,.073,23.5,.051,.144)
        box('0a182b',11.827*s,d*9.418,.073,.044,18.83,.144)

def linear(h):
    return tuple(((int(h[i:i+2],16)/255+.055)/1.055)**2.4 for i in (0,2,4))

def material(col):
    m=bpy.data.materials.new('Club | '+col)
    m.use_nodes=True
    shader=m.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value=(*linear(col),1)
    shader.inputs['Roughness'].default_value=.81
    return m

# One indexed mesh per colour. The runtime swaps X and Y for Unreal's left-handed world.
def export(name):
    with (out/name).open('wb') as dst:
        dst.write(struct.pack('<4sI',b'BPC1',len(batch)))
        for col,(verts,faces) in batch.items():
            mesh=bpy.data.meshes.new('Club '+col)
            mesh.from_pydata(verts,[],faces)
            mesh.update()
            mesh.materials.append(material(col))
            obj=bpy.data.objects.new('Club '+col,mesh)
            scene.collection.objects.link(obj)
            mesh.calc_loop_triangles()
            dst.write(struct.pack('<3fII',*linear(col),len(verts),len(mesh.loop_triangles)))
            dst.write(b''.join(struct.pack('<3f',*v) for v in verts))
            dst.write(b''.join(struct.pack('<3I',*t.vertices) for t in mesh.loop_triangles))
    print(name, len(batch), 'sections', sum(len(v) for v,_ in batch.values()), 'vertices', flush=True)

export('Pavilion.bin' if pavilion else 'Club.bin')
if pavilion:
    import terraces
    with (out/'Roof.bin').open('wb') as roof:
        roof.write(b'BPR1')
        for venue in ['Harbour','Solana','Westmere']:
            batch.clear()
            items = terraces.build(venue,box,rail,oval,solid,lettering)
            roof.write(struct.pack('<I',len(items)))
            for item in items:
                roof.write(struct.pack('<I8f',*item))
            export(venue+'.bin')
    raise SystemExit(0)

# Retain bind pose, weights, normals and triangle groups from the studio source.
assets = root.parent/'Unity'/'Assets'
raw = (assets/'StreamingAssets/CourtOne/player.bpa').read_bytes()
assert raw[:4]==b'BPA1'
clips = (assets/'Resources/JointClips.bytes').read_bytes()
assert len(clips)==227*18*12
def count(at): return struct.unpack_from('<I',raw,at)[0]
with (out/'Player.bin').open('wb') as dst:
    cursor=4+17*12
    n=count(cursor)
    cursor+=4
    dst.write(b'BPP2'+clips+raw[4:cursor])
    for i in range(n):
        dst.write(raw[cursor:cursor+38])
        cursor+=38
    sections=count(cursor)
    dst.write(raw[cursor:cursor+4])
    cursor+=4
    for mat in range(sections):
        dst.write(struct.pack('<3f',.54,.245,.128) if mat==0 else raw[cursor:cursor+12])
        cursor+=16
        if mat==0:
            (root/'Tools'/'Skin.png').write_bytes(raw[cursor+4:cursor+4+count(cursor)])
        for tex in range(2):
            cursor+=4+count(cursor)
        size=4+count(cursor)*4
        dst.write(raw[cursor:cursor+size])
        cursor+=size
    assert cursor==len(raw)

# Procedural felt and the continuous sinusoidal seam of a tennis ball.
# Generate the original texture in the same pass as the venue and player.
import numpy as np
import zlib

def png(path, colors):
    def chunk(tag, payload):
        return (struct.pack('>I',len(payload))+tag+payload+
                struct.pack('>I',zlib.crc32(tag+payload)))
    header=struct.pack('>2I5B',colors.shape[1],colors.shape[0],8,2,0,0,0)
    rgb=np.clip(colors,0,255).astype('uint8')
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+
                     chunk(b'IDAT',zlib.compress(b''.join(b'\0'+row.tobytes() for row in rgb)))+
                     chunk(b'IEND',b''))

rand=np.random.default_rng(126)
height,width=512,1024
lat,lon=np.mgrid[:height,:width].astype(float)
lon*=math.tau/width
lat=(lat/height-.5)*math.pi
dist=np.abs(lat-.82*np.cos(2*lon))/np.sqrt(1+np.square(1.64*np.sin(2*lon)/np.maximum(.05,np.cos(lat))))
fiber=rand.normal(0,12,(height,width))
seam=np.clip(1-(dist-.031)*165,0,1)
groove=np.exp(-np.square((dist-.045)/.011))
base=np.array([212,246,30])+(fiber-48*groove)[:,:,None]
felt=base+(np.array([250,252,220])-base)*seam[:,:,None]
png(root/'Tools'/'Felt.png',felt)
grit=rand.normal(0,9,(512,512))
grit+=rand.normal(0,2,(64,64)).repeat(8,0).repeat(8,1)
png(root/'Tools'/'Grit.png',np.repeat((235+grit)[:,:,None],3,axis=2))

if '--preview' in sys.argv:
    # Lighting study only. Runtime controls the animated skeleton and camera.
    other=rig.copy()
    other.data=rig.data.copy()
    scene.collection.objects.link(other)
    for obj in list(rig.children):
        if obj.type!='MESH': continue
        cp=obj.copy()
        cp.data=obj.data.copy()
        scene.collection.objects.link(cp)
        cp.parent=other
        for mod in cp.modifiers:
            if mod.type=='ARMATURE': mod.object=other
        for slot in cp.material_slots:
            if not slot.material or not slot.material.use_nodes: continue
            shader=slot.material.node_tree.nodes.get('Principled BSDF')
            if not shader: continue
            c=shader.inputs['Base Color'].default_value
            if c[0]<.005 and c[2]>.035: slot.material=material('eb5437')
    rig.location=(1.15,-12.21,0)
    rig.rotation_euler=(0,0,math.pi)
    other.location=(-2.1,11.6,0)
    other.rotation_euler=(0,0,0)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24,ring_count=12,radius=.0335,location=(.9,-11.92,1.35))
    bpy.context.object.data.materials.append(material('d4f525'))
    scene.world=bpy.data.worlds.new('Afternoon')
    scene.world.use_nodes=True
    bg=scene.world.node_tree.nodes.get('Background')
    bg.inputs[0].default_value=(.56,.74,1,1)
    bg.inputs[1].default_value=.75
    bpy.ops.object.light_add(type='SUN',location=(0,0,16))
    sun=bpy.context.object
    sun.rotation_euler=Vector((.46,.82,-1.26)).to_track_quat('-Z','Y').to_euler()
    sun.data.energy=4.6
    sun.data.angle=.08
    sun.data.color=(1,.865,.72)
    bpy.ops.object.camera_add(location=(.3,-22.8,6.9))
    camera=bpy.context.object
    camera.rotation_euler=(Vector((0,-3.65,.1))-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.lens=31
    scene.camera=camera
    scene.render.engine='CYCLES'
    scene.cycles.device='CPU'
    scene.cycles.samples=6
    scene.cycles.max_bounces=3
    scene.cycles.use_denoising=True
    scene.render.resolution_x=1440
    scene.render.resolution_y=810
    scene.render.resolution_percentage=100
    scene.render.film_transparent=False
    scene.render.image_settings.file_format='PNG'
    scene.render.filepath=str(root.parent.parent/'Harbour-Club.png')
    scene.view_settings.view_transform='AgX'
    scene.view_settings.look='AgX - Medium High Contrast'
    scene.view_settings.exposure=0
    bpy.ops.render.render(write_still=True)

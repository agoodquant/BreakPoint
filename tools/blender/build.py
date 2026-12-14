"""Build the editable Court One character. Run inside Blender with -- <seed directory> <repo>."""
import bpy
from mathutils import Vector, Matrix
from math import sin, cos, pi, sqrt, exp
from pathlib import Path
import json, sys, random

source, repo = map(Path, sys.argv[sys.argv.index('--')+1:][:2])
data = json.loads((source / 'court-seed.json').read_text())
points, palette = data['points'], data['palette']
bind = list(map(Vector, data['bind']))
random.seed(57)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
collection = scene.collection
names = ['Pelvis','Spine','Neck','Head','Thigh.L','Shin.L','Shoe.L','Thigh.R','Shin.R','Shoe.R',
         'UpperArm.L','Forearm.L','Hand.L','UpperArm.R','Forearm.R','Hand.R','Racket']

def xyz(p):
    return Vector((p[0], -p[2], p[1]))

def color(rgb):
    return tuple(((rgb >> shift & 255)/255.)**2.2 for shift in (16,8,0)) + (1,)

def material(label, rgb, roughness=.62):
    m = bpy.data.materials.new(label)
    m.diffuse_color = color(rgb)
    m.use_nodes = True
    surface = m.node_tree.nodes.get('Principled BSDF')
    surface.inputs['Base Color'].default_value = m.diffuse_color
    surface.inputs['Roughness'].default_value = roughness
    return m

skin = material('01 • Complexion',0xffffff,.56)
nodes = skin.node_tree.nodes
bsdf = nodes.get('Principled BSDF')
bsdf.inputs['Subsurface Weight'].default_value = .055
bsdf.inputs['Subsurface Scale'].default_value = .004
node = nodes.new('ShaderNodeTexImage')
node.image = bpy.data.images.load(str(source / 'skins/toigo_light_skin_male_bronze/young_lightskinned_male_diffuse_Bronze.png'))
node.location = (-680,100)
node.label = 'diffuse'
skin.node_tree.links.new(node.outputs[0],bsdf.inputs['Base Color'])
node.image.pack()

navy = material('02 • Midnight knit',0x10233c,.77)
teal = material('03 • Pacific',0x086e78,.7)
white = material('04 • Chalk',0xf1eee6,.74)
orange = material('05 • Citrus',0xff6827,.59)
black = material('06 • Graphite',0x11151c,.32)
string = material('07 • Monofilament',0xa5acac,.41)
palm = material('08 • Hands',0xc98664,.6)
brown = material('09 • Umber',0x201611,.84)
glint = material('10 • Walnut',0x332621,.82)
eye = material('11 • Cornea',0xbcb0a0,.24)
iris = material('12 • Iris',0x36261a,.4)
pupil = material('13 • Pupil',0x0c1012,.38)
trim = material('14 • Sea glass',0x87ebce,.53)

arm = bpy.data.armatures.new('Court skeleton')
rig = bpy.data.objects.new('Court One | animation rig',arm)
collection.objects.link(rig)
bpy.context.view_layer.objects.active = rig
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
parents = [-1,0,1,2,0,4,5,0,7,8,1,10,11,1,13,14,15]
for i, origin in enumerate(bind):
    bone = arm.edit_bones.new(names[i])
    bone.head = xyz(origin)
    end = {3:(0,.12,0),6:(0,0,.16),9:(0,0,.16),12:(0,-.13,0),15:(0,-.09,0),16:(0,.62,0)}
    bone.tail = xyz(origin+Vector(end[i]) if i in end else bind[i+1])
    if parents[i] >= 0:
        bone.parent = arm.edit_bones[names[parents[i]]]
bpy.ops.object.mode_set(mode='OBJECT')
arm.display_type = 'STICK'
rig.show_in_front = False
rig['joint_order'] = json.dumps(names)

class Part:
    def __init__(self, name):
        self.name = name
        self.verts, self.faces, self.weights, self.slots, self.materials, self.uv = [], [], [], [], [], []

    def point(self, pos, bone):
        self.verts.append(xyz(pos))
        self.weights.append([(bone,1.)] if isinstance(bone,int) else bone)
        return len(self.verts)-1

    def face(self, ids, mat, uv=None):
        if mat not in self.materials:
            self.materials.append(mat)
        self.slots.append(self.materials.index(mat))
        self.faces.append(ids)
        self.uv.extend(uv or [(0,0)]*len(ids))

    def finish(self, subdiv=0):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.verts,[],self.faces)
        mesh.update()
        obj = bpy.data.objects.new(self.name,mesh)
        collection.objects.link(obj)
        for m in self.materials:
            mesh.materials.append(m)
        tex = mesh.uv_layers.new(name='Court UV')
        for l,uv in zip(tex.data,self.uv):
            l.uv = uv
        for poly,m in zip(mesh.polygons,self.slots):
            poly.use_smooth = True
            poly.material_index = m
        groups = [obj.vertex_groups.new(name=n) for n in names]
        for i,wt in enumerate(self.weights):
            for b,w in wt:
                if w>0: groups[b].add([i],w,'REPLACE')
        if subdiv:
            mod = obj.modifiers.new('Tailoring','SUBSURF')
            mod.levels = mod.render_levels = subdiv
        obj.parent = rig
        obj.modifiers.new('Live joints','ARMATURE').object = rig
        return obj

    def loft(self, rows, n, mat, bone, fn):
        start = len(self.verts)
        for j in range(rows):
            for i in range(n):
                q = i*2*pi/n
                self.point(fn(j,q),bone(j,q) if callable(bone) else bone)
                if not j: continue
                a = start+(j-1)*n+i
                b = start+(j-1)*n+(i+1)%n
                self.face([a,a+n,b+n,b],mat(j,q) if callable(mat) else mat,
                    [(i/n,(j-1)/(rows-1)),(i/n,j/(rows-1)),((i+1)/n,j/(rows-1)),((i+1)/n,(j-1)/(rows-1))])

    def oval(self, pos, radii, mat, bone, n=12):
        def ring(j,q):
            h = pi*(j/(n//2)-.5)
            return Vector(pos)+Vector((radii[0]*cos(h)*cos(q),radii[1]*sin(h),radii[2]*cos(h)*sin(q)))
        self.loft(n//2+1,n,mat,bone,ring)

    def cord(self, path, radius, mat, bone, n=7):
        path = list(map(Vector,path))
        frames = []
        for j,p in enumerate(path):
            direction = (path[min(j+1,len(path)-1)]-path[max(0,j-1)]).normalized()
            axis = direction.orthogonal().normalized() if j==0 else direction.cross(frames[-1][1]).normalized()
            frames.append((axis,axis.cross(direction)))
        def ring(j,q):
            a,b = frames[j]
            r = radius(j) if callable(radius) else radius
            return path[j]+(a*cos(q)+b*sin(q))*r
        self.loft(len(path),n,mat,bone,ring)

# Keep the original UV islands and the original quad flow on the skin.
body = Part('01 | Face and limbs')
index = {}
for ids,uv in data['anatomy']:
    for i in ids:
        if i not in index:
            x,y,z,row,a,b,t,_ = points[i]
            if a==2 and y<.621:
                fade=min(1,(.621-y)/.034)
                x*=1-.25*fade
                z*=1-.14*fade
                y-=.062*fade
            if a==2:
                x*=1+.085*exp(-((y-.663)/.042)**2)
                if z>.114:
                    # Raise the lower eyelid. Build up the brow ridge and cheek bones.
                    y+=.0020*exp(-((abs(x)-.033)/.016)**2-((y-.733)/.006)**2)
                    z+=.003*exp(-((abs(x)-.03)/.021)**2-((y-.755)/.011)**2)
                    z+=.002*exp(-((abs(x)-.049)/.021)**2-((y-.715)/.016)**2)
                # Slight upward focus and a relaxed mouth.
                y+=.0026*exp(-((abs(x)-.024)/.012)**2-((y-.665)/.012)**2) if z>.118 else 0
            if a in (4,7):
                y+=.17*max(0,min(1,(y+.4)/.09))
            index[i] = body.point((x,y,z),[(a,1-t),(b,t)])
    body.face([index[i] for i in ids],skin,uv)
body.finish(1)



# Reuse shoe, sock, eye and wristband geometry from the original bind pose.
gear = Part('02 | Footwear, eyes and bands')
index = {}
tris = data['triangles']
for k in range(0,len(tris),3):
    ids = tris[k:k+3]
    x,y,z,row,b,*_ = points[ids[0]]
    if b in (5,6,8,9,11,14):
        m = {6:white,9:navy,12:black,13:string,8:orange}.get(row,white)
    elif b==3 and row in (3,4,5,6,1):
        m = {3:eye,4:iris,5:pupil,6:white,1:brown}[row]
    else: continue
    for i in ids:
        if i not in index:
            p=Vector(points[i][:3])
            if b in (11,14):
                p.x=bind[b].x+(p.x-bind[b].x)*.84
                p.z*=.85
            if b==3 and row in (4,5,6):
                cx = .031364 if p.x>0 else -.031364
                p.y = .7393+(p.y-.7417)*1.1
                p.x = cx+(p.x-cx)*1.11+.0006
                p.z+=.00135
                if row==5: p.z+=.0006
                if row==6: p.z+=.00095
            index[i]=gear.point(p,b)
    gear.face([index[i] for i in ids],m)
gear.finish()

# Sculpted swept hair over a fitted sweatband.
hair = Part('03 | Hair and headband')
def scalp(q,h,extra=0):
    a = h*pi/2
    r = cos(a)
    return Vector(((.093+extra)*cos(q)*r + .008*h, .771+(.101+extra)*sin(a), .038+(.122+extra)*sin(q)*r))
hair.loft(14,64,brown,3,lambda j,q:scalp(q,j/13))
for i in range(275):
    q = random.uniform(0,2*pi)
    rise = random.uniform(.08,.27)
    start = random.uniform(.09,.89)
    strand = []
    for j in range(7):
        u = j/6
        strand.append(scalp(q+.23*u,min(1.07,start+rise*u),.0008+.004*sin(u*pi)))
    width = random.uniform(.001,.0036)
    hair.cord(strand,lambda j:width*(1-j/6.1)**.65,glint if i%6==0 else brown,3,5)
for side in (-1,1):
    for i in range(8):
        x = side*random.uniform(.074,.078)
        z = random.uniform(.028,.074)
        hair.cord([(x,.772,z),(x,.737,z),(x*.99,.726+random.uniform(-.01,.015),z-.009)],lambda j:.004-j*.0015,brown,3)
hair.loft(10,80,lambda j,q:orange if j in (1,9) else navy,3,
    lambda j,q:((.094+.001*sin(j*pi/3))*cos(q),.753+.004*j+.008*sin(q)+.001*sin(q*9+j),.042+.127*sin(q)))
for i in range(3):
    hair.cord([(i*.009-.014,.773,.169),(i*.009-.006,.785,.169)],.002,white,3)
hair.finish()

shirt = Part('04 | Match shirt')
sections = [(-.03,.211,.159),(-.025,.211,.159),(-.022,.212,.161),(-.014,.206,.157),
    (.01,.2,.15),(.045,.19,.142),(.06,.195,.15),(.077,.182,.139),(.112,.176,.13),
    (.126,.18,.131),(.145,.173,.13),(.192,.169,.125),(.24,.172,.124),(.29,.187,.128),
    (.35,.201,.14),(.38,.208,.144),(.413,.214,.143),(.446,.222,.134),(.48,.222,.124),
    (.519,.209,.119),(.544,.17,.107),(.547,.116,.086),(.562,.087,.076),(.567,.059,.055)]
def jersey(j,q):
    h,w,d = sections[j]
    crinkle = .002*sin(7*q-30*h)+.0016*sin(14*q+26*h)
    if h<.23: crinkle += .003*sin(17*q+sin(39*h))+.002*sin(50*h+6*q)
    fold = (.002 if h>.2 else .008)*sin(4*q+24*h)
    return (cos(q)*(w+crinkle),h+fold,(d+crinkle)*sin(q))
def panels(j,q):
    if j==2: return orange
    if j>18: return navy
    if j==17: return trim
    if j>=14: return teal
    return navy
shirt.loft(len(sections),80,panels,lambda j,q:[(0,1-min(1,max(0,(sections[j][0]-.03)/.34))),(1,min(1,max(0,(sections[j][0]-.03)/.34)))],jersey)
shirt.loft(6,56,lambda j,q:orange if j==5 else navy,1,lambda j,q:(.076*cos(q),.542+.004*j-.008*sin(q),.070*sin(q)))
for i in range(3):
    shirt.cord([(.085+.009*i,.421,.137),(.096+.009*i,.44,.13)],.0023,white,1)
for side in (-1,1):
    for offset in (0,.006):
        shirt.cord([(side*w,h,z+offset) for w,h,z in [(.066,.546,.063),(.105,.52,.084),(.146,.481,.093),(.167,.45,.088),(.18,.42,.076)]],.0011,teal,1)
shirt.finish(1)
sleeves = Part('05 | Raglan sleeves')
shorts = Part('06 | Court shorts')
shorts.oval((0,-.042,0),(.196,.122,.135),white,0,36)
shorts.loft(9,52,white,0,lambda j,q:((.193+.003*sin(pi*j/8))*cos(q),-.158+.014*j,(.128+.008*sin(pi*j/8))*sin(q)))
for s in (-1,1):
    a = 10 if s < 0 else 13
    thigh = 4 if s < 0 else 7
    # Blend a shoulder yoke into a tapered upper sleeve.
    profile = [(-.191,.073),(-.186,.075),(-.18,.075),(-.175,.076),(-.132,.08),(-.072,.088),
               (-.022,.091),(.012,.09),(.033,.075),(.042,.059),(.043,.035),(.04,.003)]
    def sleeve(j,q):
        h,w = profile[j]
        f = .003*sin(9*q+26*h)+.002*cos(5*q-31*h)
        return bind[a]+Vector(((w+f)*cos(q)-s*.056*(j/11)**3,h+.002*sin(8*q),1.09*(w+f)*sin(q)))
    sleeves.loft(len(profile),36,lambda j,q:orange if j==2 else teal if j in (5,6) else navy,a,sleeve)
    shorts.loft(14,44,lambda j,q:navy if j==2 else white,thigh,
        lambda j,q:bind[thigh]+Vector(((.114+.0002*j+.004*sin(8*q+j*.32))*cos(q),-.265+j*.012+.004*sin(5*q),(.124+.001*j+.004*sin(9*q-j*.3))*sin(q))))
    shorts.cord([(s*(.219+j*.0001),-.252+.013*j,.01) for j in range(10)],.003,teal,thigh)
sleeves.finish(1)
shorts.finish(1)

hands = Part('07 | Grip and free hand')
hand = bind[15]
def at(x,y,z): return hand+Vector((x,y,z))
for a in (11,14):
    hands.oval(bind[a]+Vector((0,-.28,0)),(.036,.062,.037),palm,a,20)
hands.oval(at(0,0,-.028),(.042,.056,.024),palm,15,20)
for i in range(4):
    h=.03-i*.021
    path = [at(-.015,h,-.031),at(-.035,h,-.015),at(-.032,h,.011),at(-.013,h,.024),at(.01,h,.021),at(.019,h,.012)]
    hands.cord(path,lambda j:(.012-i*.0006)*(1-.04*j),palm,15,10)
    hands.oval(path[-1],(.009,.008,.009),palm,15)
hands.cord([at(.02,.03,-.028),at(.036,.025,-.002),at(.031,.017,.024),at(.009,.01,.034)],.013,palm,15,12)
hands.oval(at(.009,.01,.034),(.012,.013,.012),palm,15)
hands.oval(bind[12]+Vector((0,-.028,0)),(.038,.057,.021),palm,12,20)
for i in range(4):
    x = (i-1.5)*.019
    h = (.044,.058,.064,.058)[i]
    path = [bind[12]+Vector((x*(1+t*.08),-.061-t*h+.042*t*t,-.055*t*t)) for t in (0,.33,.7,1)]
    hands.cord(path,lambda j:.010-.0008*j,palm,12,10)
    hands.oval(path[-1],(.008,.009,.008),palm,12)
hands.cord([bind[12]+Vector(p) for p in [(.021,-.008,0),(.051,-.037,.016),(.06,-.063,.027)]],.012,palm,12)
hands.oval(bind[12]+Vector((.06,-.063,.027)),(.012,.013,.012),palm,12)
hands.finish(1)

bat = Part('08 | Tour racket')
bat.cord([at(0,-.105,0),at(0,-.097,0),at(0,-.083,0),at(0,.122,0)],lambda j:.022 if j<2 else .017,white,16,16)
bat.cord([at(.017*cos(t*.44),-.09+t*.00084,.017*sin(t*.44)) for t in range(245)],.00075,string,16,5)
bat.cord([at(0,.105,0),at(0,.129,0)],.018,black,16,18)
for s in (-1,1):
    bat.cord([at(0,.118,0),at(.014*s,.154,0),at(.058*s,.26,0),at(.093*s,.331,0)],.0095,black,16,12)
def rim(t,r=.135,h=.177):
    return at(r*cos(t),.46+h*sin(t),0)
bat.cord([rim(t*pi/64) for t in range(129)],.0105,lambda j,q:orange if j%64<16 else black,16,14)
bat.cord([rim(t*pi/64,.146,.188) for t in range(129)],.0015,white,16,6)
for i in range(16):
    t=(i-7.5)/8.7
    span=.177*sqrt(1-t*t)
    bat.cord([at(.135*t,.46+k*span,0) for k in (-1,1)],.00071,string,16,6)
for i in range(19):
    t=(i-9)/10
    span=.135*sqrt(1-t*t)
    bat.cord([at(k*span,.46+.177*t,.0006) for k in (-1,1)],.00071,string,16,6)
bat.finish()

# A posed preview lives on the armature. Export always reads its rest state.
import struct
raw = (repo/'Unity/Assets/Resources/JointClips.bytes').read_bytes()
pose = [Vector(x) for x in struct.iter_unpack('<3f',raw[:216])]
pose[3].y-=.039
pose[2].y-=.021
pose[3].z-=.042
pose[2].z-=.022
pose[13].x-=.002
pose[12]=Vector((.002,1.23,.498))
pose[11]=Vector((-.255,1.14,.308))
pose[16]=pose[15]+Vector((-.32,.305,.13)).normalized()*.46
for i,name in enumerate(names):
    pb = rig.pose.bones[name]
    local = Matrix.Identity(4)
    if i in (4,5,7,8,10,11,13,14):
        delta = xyz(pose[i+1]-pose[i])
        local = Vector((0,0,-1)).rotation_difference(delta.normalized()).to_matrix().to_4x4()
        local @= Matrix.Diagonal((1,1,delta.length/(.44 if i<10 else .32),1))
    if i in (15,16):
        local = Vector((0,0,1)).rotation_difference(xyz(pose[16]-pose[15]).normalized()).to_matrix().to_4x4()
    if i==12:
        local = Vector((0,0,-1)).rotation_difference(xyz(Vector((1,-.33,-.21))).normalized()).to_matrix().to_4x4()
    if i==3:
        local = Matrix.Rotation(.27,4,'Z') @ Matrix.Rotation(.025,4,'X')
    pb.matrix = Matrix.Translation(xyz(pose[15 if i==16 else i])) @ local @ Matrix.Translation(-xyz(bind[i])) @ pb.bone.matrix_local
    bpy.context.view_layer.update()
rig.select_set(False)
def aim(obj,point):
    obj.rotation_euler = (Vector(point)-obj.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(1.3,-3.05,1.49))
cam = bpy.context.object
cam.data.lens = 81
aim(cam,(-.102,0,1.35))
scene.camera = cam
for loc,size,power,tint in [((1.7,-2.4,3),2,125,(1,.89,.8)),((-2,-1,1.8),2,75,(.67,.82,1)),((.4,1.4,2.9),1.2,230,(.72,.94,1))]:
    bpy.ops.object.light_add(type='AREA',location=loc)
    lamp = bpy.context.object
    lamp.data.energy, lamp.data.size, lamp.data.color = power,size,tint
    aim(lamp,(0,0,1.26))
scene.world = bpy.data.worlds.new('Midnight')
scene.world.color = (.029,.054,.081)
scene.render.engine='CYCLES'
scene.cycles.samples=16
scene.cycles.use_denoising=True
scene.render.resolution_x,scene.render.resolution_y = 1200,1050
scene.render.resolution_percentage = 100
scene.render.filepath = '//Court-One.png'
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D':
        a.spaces.active.region_3d.view_perspective='CAMERA'
        a.spaces.active.overlay.show_overlays=False
        a.spaces.active.shading.color_type='TEXTURE'
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active = rig
art = repo/'Art'
art.mkdir(exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=str(art/'Court-One.blend'),compress=True)

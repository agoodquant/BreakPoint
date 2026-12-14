"""Export the evaluated rest mesh with UV seams, normals, two joint weights and packed maps."""
import bpy, json, math, struct
from pathlib import Path
from mathutils import Vector

root = Path(bpy.data.filepath).parent.parent
out = root / 'Unity/Assets/StreamingAssets/CourtOne'
out.mkdir(parents=True, exist_ok=True)
rig, = [o for o in bpy.context.scene.objects if o.type=='ARMATURE']
rig.data.pose_position='REST'
bpy.context.view_layer.update()
names = json.loads(rig['joint_order'])
assert len(names)==17
def unity(p):
    return p.x,p.z,-p.y

mats, indices, verts = [], [], []
graph = bpy.context.evaluated_depsgraph_get()
for obj in sorted(rig.children, key=lambda o:o.name):
    if obj.type!='MESH' or obj.hide_render: continue
    evaluated = obj.evaluated_get(graph)
    mesh = evaluated.to_mesh()
    mesh.transform(rig.matrix_world.inverted() @ evaluated.matrix_world)
    mesh.calc_loop_triangles()
    groups = {g.index:names.index(g.name) for g in obj.vertex_groups if g.name in names}
    distinct = {}
    for tri in mesh.loop_triangles:
        mat = mesh.materials[tri.material_index]
        if mat not in mats:
            mats.append(mat)
            indices.append([])
        ids = indices[mats.index(mat)]
        for li in tri.loops:
            i = mesh.loops[li].vertex_index
            uv = tuple(mesh.uv_layers.active.data[li].uv)
            key = (i,uv)
            if key not in distinct:
                v = mesh.vertices[i]
                weights = sorted([(g.weight, groups[g.group]) for g in v.groups if g.group in groups],reverse=True)
                assert weights and weights[0][0]>0, (obj.name,i)
                (a,ia),(b,ib) = (weights+[(0,0)])[:2]
                values = (*unity(v.co),*unity(v.normal),*uv,ia,ib,b/(a+b))
                assert all(math.isfinite(t) for t in values)
                distinct[key] = len(verts)
                verts.append(struct.pack('<8f2Bf',*values))
            ids.append(distinct[key])
    evaluated.to_mesh_clear()

with (out/'player.bpa').open('wb') as stream:
    def pack(fmt,*items):
        stream.write(struct.pack('<'+fmt,*items))
    stream.write(b'BPA1')
    for name in names:
        pack('3f',*unity(rig.data.bones[name].head_local))
    pack('I',len(verts))
    stream.write(b''.join(verts))
    pack('I',len(mats))
    for mat,ids in zip(mats,indices):
        shader = mat.node_tree.nodes.get('Principled BSDF')
        col = shader.inputs['Base Color'].default_value
        pack('4f',*col[:3],1-shader.inputs['Roughness'].default_value)
        textures = {n.label:n.image for n in mat.node_tree.nodes if n.type=='TEX_IMAGE'}
        for key in ('diffuse','NRM'):
            raw = textures[key].packed_file.data if key in textures else b''
            pack('I',len(raw))
            stream.write(raw)
        pack('I',len(ids))
        pack(str(len(ids))+'I',*ids)
print('Exported',len(verts),'vertices',sum(map(len,indices))//3,'triangles',len(mats),'materials')

rig.data.pose_position='POSE'
bpy.context.view_layer.update()

// Shared geometry exporter. Unity uses +Z for the opponent's end of the court.
// Base positions and normals are baked in metres. Motion samples use millimetres.
const fsys = require('fs')
function save(name, bytes) {
    fsys.writeFileSync('Unity/Assets/Resources/' + name, bytes)
}
save('Ratings.txt', roster.map(p => [p.name, ...p.a].join('|')).join('\n'))
function bake(name, verts, indices, poses = []) {
    const count = verts.length / 10
    const groups = new Map()
    for (let j = 0; j < indices.length; j += 3) {
        let [a,b,c] = indices.slice(j,j+3)
        const m = verts[a*10+9]
        if (m === 1 || m === 2 || m === 4) continue // Recreated in Unity
        const base = a*10
        const tint = verts.slice(base+6,base+9).map(v => Math.round(v*255))
        const id = tint.join(',')
        if (!groups.has(id)) groups.set(id, {tint, tris:[]})
        const pos = k => verts.slice(k*10,k*10+3)
        const normal = verts.slice(base+3,base+6)
        const axis = cross(sub(pos(b),pos(a)),sub(pos(c),pos(a)))
        if (axis.reduce((r,n,k)=>r+n*normal[k],0)<0) [b,c]=[c,b]
        groups.get(id).tris.push(a,b,c)
    }
    const blocks = []
    function int(n) { const b=Buffer.alloc(4); b.writeInt32LE(n); blocks.push(b) }
    int(count)
    const vertices=Buffer.alloc(24*count)
    for(let j=0;j<count;j++) for(let k=0;k<6;k++)
        vertices.writeFloatLE(verts[j*10+k]*(k%3===2?-1:1),24*j+k*4)
    blocks.push(vertices)
    int(groups.size)
    for(const {tint,tris} of groups.values()) {
        blocks.push(Buffer.from(tint))
        int(tris.length)
        blocks.push(Buffer.from(Uint32Array.from(tris).buffer))
    }
    int(poses.length)
    for(const v of poses) {
        if (v.length!==verts.length) throw Error('Changing mesh topology')
        const packed=Buffer.alloc(12*count)
        for(let j=0;j<count;j++) for(let k=0;k<6;k++) {
            const scale=k<3?1000:30000
            packed.writeInt16LE(Math.round(v[j*10+k]*scale*(k%3===2?-1:1)),12*j+2*k)
        }
        blocks.push(packed)
    }
    const out=Buffer.concat(blocks)
    save(name+'.bytes',out)
    console.log(name,count,'vertices',poses.length,'poses',out.length,'bytes')
}
const uploadGpu = upload
upload = (o,dynamic) => {
    bake(o===arena?'Stands':o===furniture?'Equipment':'Net', V,I)
    uploadGpu(o,dynamic)
}
scene()
for (let j=0;j<2;j++) {
    const p=make(0)
    p.spec=builds[j];p.z=0;p.x=0
    function geometry() {
        V.length=I.length=0
        athlete(p,0,0,false)
        return V.slice()
    }
    const rest=geometry(), indices=I.slice(), poses=[]
    for (let motion=0;motion<3;motion++) {
        p.motion=motion
        p.contact=motion===0?2.64:1.05
        p.meet=motion===0?[.17,2.64,-.255]:[motion===1?.8:-.8,1.05,-.46]
        for(let frame=0;frame<=16;frame++){
            p.anim=frame/8-1
            poses.push(geometry())
        }
    }
    p.anim=-2;p.run=1;p.dx=5
    for(let k=0;k<=12;k++){p.step=k*PI/6;poses.push(geometry())}
    bake('Athlete'+j,rest,indices,poses)
}

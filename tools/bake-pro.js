// Run from the repository root with the three targets and base.obj in the supplied directory.
// Source definitions and license in tools/rig-source.md.
const fs=require('fs')
const source=process.argv[2]
const read=p=>fs.readFileSync(p,'utf8')
const input=f=>read(''+source+'/'+f).split(/\r?\n/)
const sculpt=process.argv.includes("--blender")
const uv=[],surfaceUV=[],anatomy=[]
let v=[],groups={},g
for(const line of input("base.obj")){
 const [op,...args]=line.trim().split(/\s+/)
 if(op==='v')v.push(args.map(Number))
 if(op==='vt')uv.push(args.map(Number))
 if(op==='f'&&g===groups.body)surfaceUV.push(args.map(t=>uv[Number(t.split('/')[1])-1]))
 if(op==='g')g=groups[args[0]]??=[]
 if(op==='f')g.push(args.map(f=>parseInt(f)-1))
}
for(const [f,w] of [['caucasian-male-young',.68],['african-male-young',.32],['muscle',.65]])for(const line of input(f+'.target')){
 if(!/^\d/.test(line))continue
 const [i,...delta]=line.split(/\s+/).map(Number)
 v[i]=v[i].map((x,k)=>x+delta[k]*w)
}
const ids=g=>[...new Set(groups[g].flat())]

const {sqrt,cos,sin,abs,exp,PI,hypot,min,max}=Math
const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0)
const sub=(a,b)=>a.map((x,i)=>x-b[i])
const add=(a,b)=>a.map((x,i)=>x+b[i])
const mul=(a,k)=>a.map(x=>x*k)
const unit=a=>mul(a,1/(hypot(...a)||1))
const cross=([x,y,z],[a,b,c])=>[y*c-z*b,z*a-x*c,x*b-y*a]
const lerp=(a,b,t)=>add(a,mul(sub(b,a),t))
const clamp=x=>min(1,max(0,x))
const smooth=x=>clamp(x)**2*(3-2*clamp(x))
const joint=g=>{let a=ids('joint-'+g);return mul(a.reduce((s,i)=>add(s,v[i]),[0,0,0]),1/a.length)}
// Neutral bind coordinates are in metres, facing +Z.
let bind=[[0,0,0],[0,.22,0],[0,.545,0],[0,.735,.044]]
for(let s of [-1,1])bind.push([s*.104,0,0],[s*.104,-.44,0],[s*.104,-.88,0])
for(let s of [-1,1])bind.push([s*.24,.48,0],[s*.24,.16,0],[s*.24,-.16,0])
bind.push(bind[15])
const points=[],triangles=[],palette=[]
const skin=0xc18562, lip=0x9b5946,ink=0x10151b,blue=0x113955,white=0xeae9dc,ice=0x59d4c8,hair=0x2e2019
function vertex(p,col,a,b=a,w=0,t=1){
 let m=palette.indexOf(col)
 if(m<0){m=palette.length;palette.push(col)}
 return points.push([...p,m,a,b,w,t])-1
}
// Every triangle must sample one atlas row, including the edges of the lips.
function face(i,j,k){triangles.push(i,j,k)}
function surfaceFace(i,j,k){
 let a=points[i][3],b=points[j][3],c=points[k][3]
 if(a===b&&a===c)return triangles.push(i,j,k)
 let row=b===c?b:a
 for(let index of [i,j,k]){
  let v=points[index]
  triangles.push(v[3]===row?index:vertex(v.slice(0,3),palette[row],...v.slice(4)))
 }
}
function quad(a,b,c,d){face(a,b,c);face(c,d,a)}
// All procedural primitives use outward normals, counterclockwise in local XYZ.
function rings(n,rows,fn){
 let start=points.length
 for(let j=0;j<rows;j++)for(let i=0;i<n;i++){
  fn(j,2*PI*i/n)
  if(j){let l=start+(j-1)*n+i,r=start+(j-1)*n+(i+1)%n;quad(l,l+n,r+n,r)}
 }
}
function oval(p,r,col,bone,n=12){
 let h=max(6,n>>1)
 rings(n,h+1,(j,q)=>{let a=PI*(j/h-.5)
 vertex(add(p,[r[0]*cos(q)*cos(a),r[1]*sin(a),r[2]*sin(q)*cos(a)]),col,bone)})
}
function tube(a,b,r,col,bone,n=8){
 const dir=unit(sub(b,a)),x=unit(cross(dir,abs(dir[2])>.95?[1,0,0]:[0,0,1])),z=cross(x,dir)
 rings(n,2,(j,q)=>vertex(add(j?b:a,add(mul(x,r*cos(q)),mul(z,r*sin(q)))),col,bone))
}
function surface(filter,build){
 let map=new Map()
 for(let [faceId,f] of groups.body.entries()){
  if(!f.every(i=>filter(v[i])))continue
  let out=f.map(i=>{if(!map.has(i))map.set(i,build(v[i]));return map.get(i)})
  if(sculpt)anatomy.push([out,surfaceUV[faceId]])
  for(let i=2;i<out.length;i++)surfaceFace(out[0],out[i-1],out[i])
 }
}
const head=([x,y,z])=>[x*.107,.735+(y-8.36)*.107,.044+(z-.54)*.107]
const gauss=(a,b)=>exp(-a*a-b*b)
surface(([,y])=>y>6.83,([x,y,z])=>{
 let c=abs(x),eye=gauss((c-.31)/.24,(y-8.43)/.105)
 let shade=1-.33*eye-.24*gauss((c-.14)/.09,(y-7.96)/.052)-.21*gauss((c-.69)/.13,(y-8.1)/.21)
 if(y<7.96&&z>1.08)shade-=.175*clamp((7.95-y)*3)
 if(y<7.42)shade-=.24
 if(y>8.57)shade-=.23*clamp((y-8.57)*4)
 let color=z>1.48&&gauss(c/.273,(y-7.708)/.082)>.4?lip:skin
 if(z<.32&&y>7.91&&abs(x)<.742)color=hair
 return vertex(head([x,y,z]),color,2,3,smooth((y-6.98)/.52),shade)
})
for(let s of [-1,1]){
 const eye=joint(s<0?'r-eye':'l-eye')
 let p=head(eye)
 oval(p,[.0155,.0156,.0162],0xbfb4a3,3,28)
 oval(add(p,[0,0,.015]),[.0061,.0062,.0016],0x443a25,3,18)
 oval(add(p,[0,0,.0163]),[.003,.003,.0005],0x141411,3)
 oval(add(p,[-.0017,.0018,.0168]),[.0009,.0009,.0005],white,3,7)
 for(let i=0;i<44;i++){
  let t=i/44,x=s*(.117+t*.428),y=8.534+.078*sin(PI*t)-.018*t,z=1.579-.16*t*t
  tube(head([x,y,z]),head([x+s*.035,y+.015+.038*(1-t),z-.005]),.00165*(1-.53*t),hair,3,5)
 }
}
oval([0,.578,.006],[.059,.073,.057],skin,2,28)
// Panelled competition cap with curved visor and stitched band.
rings(64,15,(j,q)=>{
 let a=j*PI/28,c=cos(a)*(1+.005*cos(6*q))
 vertex([.093*cos(q)*c,.775+.103*sin(a)-.009*sin(q)*c,.046+.124*sin(q)*c],0x122d42,3,3,0,.96+.05*cos(q*6))
})
for(let j=0;j<2;j++)rings(64,2,(i,q)=>vertex([.094*cos(q),.777+.008*j+.003*i-.009*sin(q),.046+.125*sin(q)],j?blue:ice,3))
// Continuous rim and a short, curved peak sharing the front band.
rings(64,4,(j,q)=>vertex([.094*cos(q),.755+j*.008-.009*sin(q),.046+.125*sin(q)],blue,3))
function peak(i,r,h){
 const u=i/20-1, arch=sqrt(1-.88*u*u)
 return [.088*u,.769-.012*u*u-.006*r+h,.046+arch*(.114+.079*r)]
}
for(let i=0;i<40;i++){
 for(const h of [0,.005]){
  let f=[peak(i,0,h),peak(i,1,h),peak(i+1,1,h),peak(i+1,0,h)].map(p=>vertex(p,blue,3))
  quad(...(h?f:f.reverse()))
 }
 tube(peak(i,1,.002),peak(i+1,1,.002),.003,0x6caeaf,3)
}
for(let i=-1;i<=1;i++)tube([i*.011-.004,.79,.168],[i*.011+.004,.805,.164],.002,ice,3)
// Uniform. Torso weights transition across the lower ribs.
const cut=[[-.09,.199,.146],[-.02,.204,.151],[.006,.191,.138],[.018,.203,.148],[.04,.192,.147],[.065,.195,.15],[.098,.175,.134],[.131,.182,.138],[.15,.171,.126],[.21,.171,.121],[.29,.191,.127],[.35,.203,.139],[.4,.211,.142],[.451,.22,.131],[.5,.209,.109],[.534,.141,.088],[.559,.09,.077],[.568,.074,.071]]
rings(72,cut.length,(j,q)=>{
 let [y,w,d]=cut[j],f=sin(14*q+y*25)*.0018+sin(7*q-y*34)*.0022
 let fold=sin(q*5+31*y)*.0034
 vertex([(w+f)*cos(q),y+fold,(d+f)*sin(q)],blue,0,1,smooth((y-.04)/.36),.93+f*16+fold*9)
})
rings(48,3,(j,q)=>vertex([.093*cos(q),.552+j*.009-.01*sin(q),.083*sin(q)],ice,1))
for(let i=-1;i<=1;i++)tube([.092+i*.01,.413,.132],[.1+i*.01,.432,.124],.002,white,1)
oval([0,-.03,0],[.22,.134,.15],white,0,24)
for(let s of [-1,1]){
 const side=s===1?'l-':'r-',leg=s===1?7:4,arm=s===1?13:10
 // Transfer anatomical limb sections to the straight bind pose.
 for(let isArm of [false,true]){
  let base=isArm?arm:leg
  const [a,b,c]=(isArm?['shoulder','elbow','hand']:['upper-leg','knee','ankle']).map(n=>joint(side+n))
  let tangent=unit(sub(c,a)),lateral=unit(cross([0,0,1],tangent)),forward=cross(tangent,lateral)
  let axis=unit(sub(b,a)),next=unit(sub(c,b)),mid=unit(add(axis,next))
  surface(([x,y,z])=>s*x>0&&(isArm?s*x>2.28&&y>2.32&&dot(sub([x,y,z],c),next)<.1:y<-1.5&&y>-7.6&&s*x<3),p=>{
   let lower=dot(sub(p,b),mid)>0
   let t=lower?dot(sub(p,b),next)/hypot(...sub(c,b)):dot(sub(p,a),axis)/hypot(...sub(b,a))
   let line=lower?lerp(b,c,t):lerp(a,b,t)
   let off=sub(p,line),h=(lower?1:0)+t
   let k=isArm?.109:.102
   let pos=add(bind[base],[dot(off,lateral)*k,-h*(isArm?.32:.44),dot(off,forward)*k])
   return vertex(pos,skin,base,base+1,smooth((h-.83)/.34),.93+.06*sin(h*7))
  })
 }
 function cuff(bone,from,to,radius,color,taper=0){
  rings(32,6,(j,q)=>{
   let w=radius+j*taper/5+.0018*sin(q*9+j*.38)
   vertex(add(bind[bone],[w*cos(q),-to+(to-from)*j/5,w*sin(q)]),color,bone,bone,0,.95+.065*sin(q*9+j*.38))
  })
 }
 oval(bind[arm],[.094,.081,.095],blue,arm,24)
 cuff(arm,0,.206,.087,blue,.011)
 cuff(arm,.179,.188,.09,ice)
 cuff(arm,.193,.198,.089,0x327e91)
 cuff(arm+1,.226,.305,.05,white)
 cuff(arm+1,.251,.26,.051,blue)
 oval(bind[arm+2],[.044,.062,.047],skin,arm+2,16)
 for(let i=0;i<4;i++){
  let f=add(bind[arm+2],[s*.019,.019-i*.019,.023])
  oval(f,[.032,.011,.025],skin,arm+2,12)
  oval(add(f,[-s*.025,0,.014]),[.018,.009,.013],skin,arm+2,10)
 }
 oval(add(bind[arm+2],[-s*.03,.012,.025]),[.018,.032,.02],skin,arm+2,12)
 cuff(leg,-.035,.272,.124,white,.016)
 cuff(leg,.248,.254,.128,blue)
 cuff(leg+1,.208,.451,.046,white,.017)
 cuff(leg+1,.221,.231,.064,blue)
 cuff(leg+1,.24,.249,.063,ice)
 let foot=bind[leg+2]
 oval(add(foot,[0,-.017,.054]),[.061,.063,.148],white,leg+2,24)
 oval(foot,[.062,.075,.084],white,leg+2,18)
 oval(add(foot,[0,-.055,.053]),[.068,.029,.157],ink,leg+2,24)
 oval(add(foot,[0,-.045,.053]),[.069,.03,.157],white,leg+2,24)
 for(let i=0;i<5;i++)tube(add(foot,[-.034,.046-i*.004,.035+i*.017]),add(foot,[.034,.046-i*.004,.04+i*.017]),.003,0x939fa1,leg+2)
 for(let k of [-1,1])tube(add(foot,[k*.057,.013,.01]),add(foot,[k*.057,-.02,.118]),.006,blue,leg+2)
}
// The racket's string bed lies in local XY. The grip is the hand pivot.
const hand=bind[16],r=(x,y)=>add(hand,[x,y,0]),rim=q=>r(.135*cos(q),.46+.177*sin(q))
tube(r(0,-.092),r(0,.13),.017,white,16,14)
for(let k of [-1,1])tube(r(0,.115),r(k*.093,.332),.011,ink,16)
for(let i=0;i<56;i++)tube(rim(i*PI/28),rim((i+1)*PI/28),.011,i%28<12?ice:ink,16)
for(let i=-8;i<=8;i++){
 let t=i/9,u=sqrt(1-t*t)
 tube(r(.135*t,.46-.177*u),r(.135*t,.46+.177*u),.001,0x9da7a6,16,4)
 tube(r(-.135*u,.46+.177*t),r(.135*u,.46+.177*t),.001,0x9da7a6,16,4)
}
if(sculpt){
 fs.writeFileSync(source+'/court-seed.json',JSON.stringify({bind,points,triangles,palette,anatomy}))
 return
}
const out=[]
const u32=i=>{let b=Buffer.alloc(4);b.writeUInt32LE(i);out.push(b)}
const floats=a=>{if(!a.every(Number.isFinite))throw Error('Bad vertex');out.push(Buffer.from(Float32Array.from(a).buffer))}
u32(palette.length);palette.forEach(u32);floats(bind.flat());u32(points.length);floats(points.flat());u32(triangles.length);out.push(Buffer.from(Uint32Array.from(triangles).buffer))
fs.writeFileSync('Unity/Assets/Resources/Professional.bytes',Buffer.concat(out))
console.log(points.length,'vertices',triangles.length/3,'triangles')

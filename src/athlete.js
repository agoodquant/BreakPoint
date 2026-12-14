function racket(hand,dir,n,col){
let d=unit(dir),w=unit(cross(n,d)),center=add(hand,mul(d,.46))
function point(x,y){return add(center,add(mul(d,.18*y),mul(w,.133*x)))}
rod(add(hand,mul(d,-.08)),add(hand,mul(d,.13)),.018,white)
for(let j of [-1,1])rod(add(hand,mul(d,.115)),point(j*.58,-.81),.011,dark)
let last=point(1,0)
for(let j=1;j<=36;j++){let a=j*PI/18,v=point(cos(a),sin(a));rod(last,v,.012,j<6||j>30||j>12&&j<23?col:dark,5,6);last=v}
for(let j=-7;j<=7;j++){
let k=j/8,f=Math.sqrt(1-k*k)
rod(point(f,k),point(-f,k),.0014,0xb7c5ce,0,3);rod(point(k,f),point(k,-f),.0014,0xb7c5ce,0,3)}}
function athlete(p,i,t,intro){
const a=p.spec,kit=a[5],[skin,hair,shirt,trim,shorts]=gear[kit],sg=i?-1:1,handed=a[3]?-1:1
let run=p.run,step=p.step,st=sin(step),slide=a[4]===1?run*abs(p.dx)/8:0
let serve=p.motion===0,fh=p.motion===1,two=p.motion===2&&a[2]===1&&!p.slice,high=p.over||serve
let u=p.anim??-2,prep=ease((u+1.12)/.67),finish=ease((u-.43)/.57),power=prep*(1-finish),wind=prep*(1-ease((u+.32)/.42)),follow=ease((u+.05)/.53)*(1-finish)
let ext=power*ease((u+.32)/.32)*(1-ease(u/.39)),loop=fh&&a[1]===1,whip=fh&&a[1]===2
let jump=high?.19*ext:0,crouch=.032+.049*(1-run)+wind*(serve?.137:.098)+slide*.09+(high?0:clamp(1-(p.contact||1),0,.88)*power*.205)
let hip=.962-crouch+jump+abs(st)*.043*run+.007*sin(4*t)
let twist=(high||fh?1:-1)*(-wind*(serve?1.13:fh?.94:1.1)+follow*(two?1.18:.9)+.26*ext)+sin(2*t)*.038+clamp(p.dx*sg*handed*.055,-.34,.34)
let bend=(.104+run*.19+slide*.105+.052*wind)*(1-power*.34)-(high?.28*wind:0)
let tilt=clamp(p.dx*sg*handed*.025,-.19,.19)+(high?-.13*wind:(fh?1:-1)*.15*power)
const at=(x,y,z,r=0)=>[x*cos(r)+z*sin(r)+tilt*max(0,y-hip),y,z*cos(r)-x*sin(r)-bend*max(0,y-hip)]
let startVertex=V.length
const rig=p.rig
if(rig){
 rig[0]=[0,hip,0]
 rig[1]=at(0,hip+.22,0)
 rig[2]=at(0,hip+.545,0)
 rig[3]=at(0,hip+.735,-.044)
 rig[17]=[twist,bend,tilt]
}
function joint(from,to,len,pole){
 let axis=unit(sub(to,from)),b=unit(cross(axis,cross(pole,axis)))
 return add(mix(from,to,.5),mul(b,Math.sqrt(max(.0003,len*len-hypot(...sub(to,from))**2*.25))))}
for(let k of [-1,1]){
 let lift=max(0,k*cos(step))*run*(1-slide*.66),stride=run*st,shift=clamp(abs(p.dx)/6,0,1),toe=k*(.092+.11*wind)
 let width=.26+.07*wind+slide*.15-(serve?.101*power:0)
 let foot=[k*width+stride*.17*shift,.085+lift*.245+jump,k*(.105+.32*stride*(1-.7*shift))+lift*.125+wind*k*(serve?.144:fh?.065:-.122)+follow*k*.07]
 let pelvis=at(k*.095,hip,0,twist*.5)
 let knee=joint(pelvis,foot,.452,[k*.32,-.1,-1])
 if(rig)rig.splice(k<0?4:7,3,pelvis,knee,foot)
 loft(pelvis,knee,[[0,.108],[.32,.102],[.58,.091],[.75,.077],[.95,.058],[1,.057]],skin,5)
 loft(pelvis,knee,[[-.041,.103],[.12,.122],[.38,.119],[.5,.109],[.58,.111],[.585,.087]],shorts,6,16)
 loft(pelvis,knee,[[.51,.116],[.536,.115]],kit===2?trim:shirt,6)
 oval(knee,.059,.067,.064,skin,5)
 loft(knee,foot,[[0,.056],[.14,.064],[.29,.07],[.48,.061],[.66,.046],[.84,.036],[1,.032]],skin,5)
 loft(knee,foot,[[.55,.061],[.63,.055],[.81,.044],[.92,.047],[1,.045]],white,6)
 for(let q of [.58,.64])loft(knee,foot,[[q,.061-(q-.58)*.09],[q+.029,.059-(q-.58)*.09]],shirt,6)
 let shoe=add(foot,[toe*.12,0,-.058]),heel=add(shoe,[0,0,.074])
 oval(shoe,.064,.065,.145,white,6);oval(heel,.063,.08,.08,white,6)
 oval(add(shoe,[0,-.047,0]),.069,.037,.153,dark)
 oval(add(shoe,[0,-.03,0]),.071,.033,.154,white)
 oval(add(heel,[0,-.012,.052]),.059,.049,.034,trim)
 for(let j=-1;j<=2;j++)rod(add(shoe,[-.039,.056,j*.019]),add(shoe,[.039,.056,j*.019-.016]),.004,0xabb9cc)
 for(let j of [-1,1])rod(add(shoe,[.061*j,-.01,-.049]),add(shoe,[.064*j,.041,.048]),.008,shirt)
}
oval(at(0,hip-.039,0),.204,.126,.134,shorts,6,16)
function kitRing(h,rx,rz,j,col){
 let base=V.length/10
 for(let k=0;k<32;k++){
 let q=k*PI/16,dx=cos(q),dz=sin(q),r=twist*(.44+.56*h),wave=sin(5*q+h*10+t*.84)*.003+sin(11*q-11*h)*.002
 let pos=at((rx+wave)*dx,hip+h*.585,(rz+wave)*dz,r)
 let n=unit([dx*cos(r)+dz*1.42*sin(r),h>.87?.75:h<.27?.115:-.11,dz*1.42*cos(r)-dx*sin(r)])
 vertex(pos,n,(k===0||k===16)&&h<.84?trim:col,6)
 if(j){let l=base+k,f=base+(k+1)%32;I.push(l-32,l,f,f,f-32,l-32)}
 }}
let rings=[[-.015,.223,.166],[.026,.217,.156],[.06,.203,.149],[.116,.189,.127],[.166,.191,.129],[.195,.179,.124],[.23,.186,.127],[.31,.169,.117],[.42,.171,.123],[.57,.199,.139],[.68,.222,.144],[.76,.227,.145],[.82,.219,.134],[.87,.213,.12],[.93,.177,.105],[.98,.109,.086],[1,.076,.073]]
rings.forEach(([h,x,z],j)=>kitRing(h,x,z,j,j===0?trim:shirt))
let neck=at(0,hip+.58,0),head=at(0,hip+.731,-.051)
loft(neck,head,[[0,.078],[.44,.064],[1,.057]],skin,5)
oval(neck,.093,.026,.081,trim,6)
for(let j=-1;j<=1;j++)rod(at(j*.021-.012,hip+.498,.133,twist),at(j*.021+.003,hip+.526,.128,twist),.0045,trim)
let turn=twist*.31+(high?.12:fh?-.14:.14)*power
function hp(x,y,z){return add(head,[x*cos(turn)+z*sin(turn),y-(high?.36*power:0)*z,z*cos(turn)-x*sin(turn)])}
// Original heads. Keep topology fixed through every sampled pose.
const jaw=kit%2?.083:.075, cheek=kit%2?.095:.088, brow=kit%2?.039:.035
const shades=kit%2?[0x663329,0x48231c,0x241816]:[0x9e5542,0x763b32,0x43291d]
const profile=[
 [-.126,.029,.039,-.056],[-.117,.048,.054,-.046],[-.098,.065,.069,-.031],
 [-.081,jaw,.081,-.019],[-.061,jaw+.004,.09,-.012],[-.043,cheek-.004,.098,-.007],
 [-.023,cheek,.103,-.004],[-.01,cheek-.002,.099,-.002],[.006,cheek,.108,-.002],
 [.024,.091,.11,0],[.056,.089,.106,.003],[.085,.08,.096,.006],
 [.108,.065,.078,.006],[.123,.044,.057,.007],[.132,.003,.004,.007]]
for(let j=0;j<profile.length;j++){
 const [y,w,d,offset]=profile[j],start=V.length/10
 for(let k=0;k<40;k++){
  let theta=k*PI/20,dx=cos(theta),dz=sin(theta),x=dx*w
  let z=offset+dz*d
  if(dz<0) {
   const gauss=(u,v,rx,ry)=>Math.exp(-(((abs(x)-u)/rx)**2+((y-v)/ry)**2))
   z+=.009*gauss(brow,-.01,.019,.012)-.009*gauss(.052,-.028,.025,.023)-.008*gauss(0,-.06,.032,.025)
   z-=.014*gauss(.035,.002,.033,.069)
  }
  let n=unit([dx*cos(turn)+dz*sin(turn),clamp(y*6,-.8,.9),dz*cos(turn)-dx*sin(turn)])
  vertex(hp(x,y,z),n,skin,5)
  if(j){let l=start+k,r=start+(k+1)%40;I.push(l-40,l,r,r,r-40,l-40)}
 }
}
oval(hp(0,.078,.012),.097,.066,.107,hair,8,20)
oval(hp(0,.019,.066),.084,.093,.053,hair,8,16)
for(let k of [-1,1]){
 oval(hp(k*.089,-.013,0),.014,.032,.016,skin,5,12)
 oval(hp(k*.096,-.012,-.009),.006,.017,.007,shades[0],5,8)
 oval(hp(k*brow,-.009,-.103),.016,.0054,.006,0xddcfc1,0,12)
 oval(hp(k*brow,-.009,-.109),.005,.005,.002,shades[2],0,10)
 oval(hp(k*brow,-.009,-.111),.0027,.003,.001,0x100d0c,0,8)
 rod(hp(k*.019,-.008,-.108),hp(k*brow,-.004,-.11),.0016,shades[1])
 rod(hp(k*brow,-.004,-.11),hp(k*.052,-.009,-.104),.0017,shades[1])
 rod(hp(k*.016,.005,-.123),hp(k*.044,.01,-.114),.0048,hair)
 rod(hp(k*.044,.01,-.114),hp(k*.061,.007,-.096),.003,hair)
 oval(hp(k*.011,-.045,-.117),.008,.007,.009,skin,5,10)
 oval(hp(k*.009,-.048,-.124),.004,.002,.002,shades[1],5,7)
 rod(hp(0,-.068,-.114),hp(k*.024,-.071,-.107),.0032,shades[1])
 rod(hp(0,-.073,-.114),hp(k*.019,-.072,-.109),.0038,shades[0])
}
loft(hp(0,-.047,-.124),hp(0,.009,-.113),[[0,.009,.009],[.13,.012,.012],[.35,.009,.009],[.82,.007,.006],[1,.009,.006]],skin,5,14)
if(kit===0||kit===2){
 let cap=kit===0?0xf4f6f3:dark
 oval(hp(0,.082,0),.105,.076,.124,cap,6,18)
 oval(hp(0,.052,-.106),.104,.012,.101,cap,6,20)
 oval(hp(0,.154,0),.012,.009,.012,shirt,6,8)
 loft(hp(0,.039,0),hp(0,.066,0),[[0,.105,.121],[1,.106,.122]],cap,6,20)
 rod(hp(-.039,.055,.117),hp(.039,.055,.117),.008,shirt)
}else{
 for(let j=0;j<14;j++)oval(hp(.067*cos(j*PI/7),.102+sin(j*13)*.012,.079*sin(j*PI/7)),.033,.043,.038,hair,8,7)
 if(kit===3)loft(hp(0,.019,0),hp(0,.051,0),[[0,.103,.127],[1,.103,.125]],trim,6,18)
}

let rest=at(.179,hip+.187+strideHand(),-.396,twist*.3),grip=rest,dir=[.69,.61,-.38],left=at(-.17,hip+.225-strideHand(),-.389),guide=[0,.2,1]
function strideHand(){return st*.122*run}
let backswing=at(fh?.44:-.39,hip+(p.slice?.47:.29),fh?.16:.015,twist*.18)
let backDir=fh?[.37,loop?.9:.6,.76]:[-.45,.59,.72]
if(high){
 let compact=a[0]===0
 backswing=at(.31,hip+(compact?.74:.62),.28);backDir=[-.21,-.97,.4]
 left=mix(left,at(-.16,hip+1.056,-.249),wind)
 left=mix(left,at(-.25,hip+.176,-.308),ext)
}else{
 left=mix(left,at(fh?-.1:-.41,hip+.46,fh?-.64:.21),wind)
 left=mix(left,at(-.31,hip+.18,fh?-.15:.37),follow)
}
grip=mix(grip,backswing,prep)
dir=mix(dir,backDir,prep)
let h=p.contact??1.03,contact=p.meet||[fh?.85:-.85,h,-.46]
let anchor=at(.19,hip+.468,0,twist),toward=unit(sub(contact,anchor))
let square=high?[.07,.99,-.09]:[(fh?1:-1)*.9,clamp((h-1.21)*.96,-.75,.6),-.26]
let contactDir=unit(mix(square,toward,.42))
let atHit=sub(contact,mul(contactDir,.46))
let drive=ease((u+(high?.38:.34))/(high?.38:.34))
grip=mix(grip,atHit,drive)
dir=mix(dir,contactDir,drive)
if(!high&&!p.slice)grip[1]-=(loop?.46:.19)*sin(PI*drive)
let ending=high?at(-.29,hip+.04,-.33):p.slice?at(fh?.35:-.36,hip+.16,-.49):fh?at(loop?.05:-.291,hip+(loop?.83:whip?.39:.58),-.218):at(two?.31:.6,hip+(two?.59:.55),two?-.25:.09)
let lastDir=high?[-.57,-.77,.32]:p.slice?[fh?.89:-.89,-.3,-.338]:fh?[-.71,loop?.63:whip?.11:.4,.618]:[.59,.58,.57]
let over=ease(u/(high?.5:.455))
grip=mix(grip,ending,over)
grip[2]-=sin(over*PI)*.24
dir=mix(dir,lastDir,over);dir[2]-=sin(PI*over)*(loop?.33:1.14)
grip=mix(grip,rest,finish);dir=unit(mix(dir,[.69,.61,-.38],finish))
if(p.slice)guide=[0,.79,.56]
if(serve&&u<-.25&&u>-.96){
 let v=ease((u+.96)/.48)*(1-ease((u+.57)/.32))
 grip=mix(grip,at(.41,hip+.68,.066),v);dir=unit(mix(dir,[.09,.95,.25],v))}
function arm(k,goal){
 let shoulder=at(k*.2,hip+.469,0,twist)
 let hand=add(shoulder,mul(unit(sub(goal,shoulder)),min(hypot(...sub(goal,shoulder)),.663)))
 let elbow=joint(shoulder,hand,.334,[k*.84,-1,.49])
 if(rig)rig.splice(k<0?10:13,3,shoulder,elbow,hand)
 oval(shoulder,.083,.086,.093,shirt,6)
 loft(shoulder,elbow,[[0,.072],[.44,.073],[.72,.057],[1,.041]],skin,5)
 loft(shoulder,elbow,[[0,.085],[.18,.087],[.4,.08],[.55,.077],[.56,.059]],shirt,6)
 loft(shoulder,elbow,[[.5,.079],[.542,.078]],trim,6)
 oval(elbow,.044,.046,.047,skin,5,8)
 loft(elbow,hand,[[0,.044],[.17,.052],[.38,.049],[.67,.035],[1,.026]],skin,5)
 loft(elbow,hand,[[.66,.043],[.83,.039]],k===1?trim:white,6)
 oval(hand,.039,.047,.043,skin,5,10)
 for(let j=-1;j<=1;j++)oval(add(hand,[.006,j*.015,-.029]),.028,.009,.014,skin,5,6)
 return hand
}
let mainHand=arm(1,grip)
if(power>.94&&abs(u)<.13){
 let ideal=unit(sub(contact,mainHand))
 dir=unit(mix(dir,ideal,1-ease(abs(u)/.13)))}
if(two)left=mix(left,add(mainHand,mul(dir,.09)),power)
let support=arm(-1,left)
racket(mainHand,dir,guide,trim)
for(let k=startVertex;k<V.length;k+=10){
 V[k]=p.x+V[k]*sg*handed;V[k+2]=p.z+V[k+2]*sg;V[k+3]*=sg*handed;V[k+5]*=sg}
p.racquet=add(mainHand,mul(dir,.46))
if(rig)rig[16]=p.racquet
p.hold=[p.x+sg*handed*support[0],support[1],p.z+sg*support[2]]
}
function exhibit(t){
 let i=lab?edit:0,p=make(i),a=p.spec,d=lab?demo:1+Math.floor(demoTime/3.9)%2
 let time=lab?demoTime%3.9:demoTime%3.9
 let u=clamp((time-1.68)/(time<1.68?1.2:1.27),-1.2,1.12)
 p.motion=d;p.anim=u;p.z=10.75;p.x=0;p.contact=d===0?2.64:d===1?1.07:.95
 p.meet=d===0?[.17,2.64,-.255]:[d===1?.9:-.826,p.contact,-.478]
 let v=lab?viewMode:0,r=([.665,1.41,2.65][v]+.127*sin(t*.55)),rad=d===0?4.86:4.33
 let eye=[sin(r)*rad,1.24+.18*sin(.59*t),p.z+cos(r)*rad]
 
 if(i){eye[0]*=-1;eye[2]=p.z-(eye[2]-p.z)}
 let off=d===0?1.16:d===1?.949:1.283
 let look=[-cos(r)*off*(i?-1:1),d===0?1.36:1.032,p.z+sin(r)*off*(i?-1:1)]
 athlete(p,i,t,true)
 if(lab){
 $('marker').style.width=(time/3.9*100)+'%'
 let hit=p.meet.slice(),sg=i?-1:1,h=a[3]?-1:1
 let q=[sg*h*hit[0],hit[1],p.z+sg*hit[2]]
 if(d===0&&u<0){let w=clamp((u+1)*1.19,0,1);q=mix([-.23*sg*h,1.07,p.z-.37*sg],q,w);q[1]+=sin(w*PI)*(a[0]===1?1.01:.52)}
 else{q[2]-=abs(u)*sg*6.5;q[1]+=u*(d===0?-1.3:1.46);q[0]-=u*h*sg*1.45}
 if(u<.56&&(d===0||u>-.62))oval(q,.046,.046,.046,0xeaff23,3,12)}
 return [eye,look,d===0?2.52:2.76]
}

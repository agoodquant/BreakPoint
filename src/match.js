let tape=[],movie=null,filmSpeed=.45
function capture(dt){
 if(!['toss','live'].includes(state))return
 tape.push({dt,state,server,timer,players:players.map(p=>({...p})),ball:{...ball}})
 while(tape.length>320)tape.shift()
}
function replay(){
 if(movie){movie=null;trail=[];$('playback').hidden=true;keys={};return}
 if(!tape.length||!['live','point','ready'].includes(state))return
 let hit=tape.length-1
 while(hit>0&&!(tape[hit].ball.age<.018&&tape[hit].state==='live'))hit--
 let target=hit?1-tape[hit].ball.to:server
 movie={index:0,elapsed:0,target,hit,eye:null,pan:null};trail=[];keys={};$('playback').hidden=false
 $('playback').textContent='◉　SLOW MOTION　 /　 R TO EXIT'
}
function screenReplay(t,dt){
 let live=[state,players,ball,server,timer,flash,cam],v=tape[movie.index]
 state=v.state;players=v.players;ball=v.ball;server=v.server;timer=v.timer;flash=0;cam=1
 frame(t)
 ;[state,players,ball,server,timer,flash,cam]=live
 movie.elapsed+=dt*filmSpeed
 while(movie.elapsed>=v.dt){movie.elapsed-=v.dt;if(++movie.index===tape.length){replay();break}v=tape[movie.index]}
}
function pose(){
 for(let i of [0,1]){
 let p=players[i],b=ball,sg=i?-1:1
 if(p.swing>0){p.anim=1-p.swing/.54;continue}
 p.anim=-2
 if(state==='toss'&&server===i){
  p.motion=0;p.over=false;p.slice=false;p.anim=clamp(timer/serveTime(p)-1,-1,-.025);p.contact=2.64;p.meet=[.17,2.64,-.255]
 }else if(state==='live'&&b.to===i&&p.ready>0){
  let tt=(p.z-sg*.47-b.z)/b.vz
  p.anim=clamp(-tt/.4,-1.16,-.018);p.motion=sideOf(p,i)>0?1:2;p.over=b.h>1.85&&!b.bounce&&!b.isServe;p.slice=p.kind===2
  let H=clamp(b.h+b.vh*max(0,tt)-.5*b.g*max(0,tt)**2,.44,2.46)
  p.contact=H;p.meet=[clamp((b.x+b.vx*tt-p.x)*sg*(p.spec[3]?-1:1),-1.12,1.12),H,-.47]
 }else if(state==='ready'&&server===i){p.motion=0;p.anim=-1.17}
 }}
let state='menu',players=[],ball,keys={},timer=0,server=0,mode=0,level=1,points,games,winner,round=0,draw=[],rally=0,total=0,stats,ac,muted=false,flash=0,msg='',particles=[],trail=[],shake=0,clock=0,slow=0,oldState,edge=1
const make=(i,r)=>({spec:builds[i].slice(),anim:-2,contact:1,meet:null,motion:1,over:false,slice:false,dz:0,x:0,z:i?-11:11,dx:0,step:0,run:0,swing:0,r,charge:0,kind:0,ready:0,side:i?-1:1})
function audioStart(){try{ac??=new AudioContext();ac.resume()}catch{}}
function sound(f,d,v=.12,end=f,noise=false){
if(!ac||muted)return
let g=ac.createGain(),o,t=ac.currentTime
if(noise){let a=ac.createBuffer(1,Math.ceil(d*ac.sampleRate),ac.sampleRate),b=a.getChannelData(0);for(let j=0;j<b.length;j++)b[j]=Math.random()*2-1;o=ac.createBufferSource();o.buffer=a;let filter=ac.createBiquadFilter();filter.frequency.value=f;o.connect(filter);filter.connect(g)}
else{o=ac.createOscillator();o.frequency.value=f;o.frequency.exponentialRampToValueAtTime(end,t+d);o.connect(g)}
g.gain.setValueAtTime(v,t);g.gain.exponentialRampToValueAtTime(.0001,t+d);g.connect(ac.destination);o.start();o.stop(t+d)}
function impact(big){sound(205,.18,big?.44:.28,53);sound(2400,.11,.34,0,true);if(big){shake=4;sound(520,.19,.08,1150)}}
function show(t,d=.65){msg=t;flash=d}
function serve(){
state='ready';timer=0;rally=0;trail=[];particles=[];flash=0;edge=total%2?-1:1
for(let i of [0,1]){let p=players[i];Object.assign(p,make(i,p.r));p.z=(i?-1:1)*(i===server?12.2:11.5);p.x=(i?-1:1)*edge*(i===server?1.2:1.9)}
ball={x:players[server].x,z:players[server].z,h:1.4};updateScore()}
function start(reset=true){
tape=[];movie=null;$('playback').hidden=true;
audioStart();keys={};$('modal').hidden=$('menu').hidden=true;$('hud').hidden=false
mode=pick('mode');level=pick('level')
if(reset){round=0;draw=[profile(1)];let pool=roster.filter(p=>p!==profile(0)&&p!==profile(1));for(let i of [38,18,5])draw.push(pool.splice(Math.floor(Math.random()*i),1)[0])}
players=[make(0,profile(0)),make(1,mode===1?draw[round]:profile(1))]
points=[0,0];games=[0,0];stats={best:0,aces:[0,0],winners:[0,0]};server=total=0;serve()}
const tie=()=>mode===2&&games.every(x=>x===2),cpu=i=>i===1&&mode!==3
function pts(i){if(mode!==2||tie())return points[i]
if(min(...points)>=3)return points[i]>points[1-i]?'AD':'40'
return [0,15,30,40][points[i]]}
function updateScore(){
$('score').innerHTML='<small>'+(['Quick 7','Cup　'+(round+1)+' / 4','Short set','Local 2P'][mode])+'　·　'+(mode===2&&!tie()?'Games　 Pts':'First to 7')+'</small>'+players.map((p,i)=>'<div style="color:'+colors[i]+'"><span style="float:right">'+(mode===2?games[i]+'　':'')+pts(i)+'</span>'+(server===i?'• ':'')+p.r.name+'</div>').join('')}
function point(i,why){
if(state!=='live')return
state='point';timer=0;winner=-1;total++;let tb=tie()
if(rally===1&&i===server)stats.aces[i]++
if(why==='WINNER')stats.winners[i]++
points[i]++
let title=why==='WINNER'&&rally===1?'ACE':why
if(mode===2&&!tb){
if(points[i]>=4&&points[i]-points[1-i]>=2){games[i]++;points=[0,0];server=1-server;total=0;title='GAME';if(games[i]===3)winner=i}
}else{if(total%2)server=1-server;if(points[i]>=7&&points[i]-points[1-i]>=2)winner=i}
if(winner>=0)title='MATCH'
show(title+'  /  '+players[i].r.name.split(' ').pop().toUpperCase(),1.55);updateScore()
sound(1250,1.6,.29,0,true);sound(i?255:510,.4,.13,i?180:760)}
const bindings=[['ArrowLeft','ArrowRight','ArrowUp','ArrowDown','Space','KeyX','KeyC','KeyV'],['KeyA','KeyD','KeyS','KeyW','KeyF','KeyG','KeyH','KeyJ']]
function control(i){let b=bindings[i],k=j=>+!!keys[b[j]];return {x:k(1)-k(0),z:k(3)-k(2),shot:k(7)?4:k(6)?3:k(5)?2:k(4)?1:0}}
function strike(i,kind,aim,depth,quality,isServe=false){
let p=players[i],a=p.r.a,b=ball,dir=i?1:-1,volley=!isServe&&!b.bounce,smash=volley&&b.h>1.85,big=quality>.82||smash
if(isServe){b.x=p.x-dir*.17*(p.spec[3]?-1:1);b.h=2.64;b.z=p.z+dir*.255;kind=1}
let fore=(b.x-p.x)*(i?-1:1)*(p.spec[3]?-1:1)>0,spin=isServe?p.spec[0]===2:fore&&p.spec[1]===1&&kind===1&&!volley
let curve=!isServe&&fore&&p.spec[1]===2&&kind===1?(p.spec[3]?-1:1)*dir*3.1:0
let lob=kind===3,drop=kind===4,slice=kind===2,skill=a[isServe?0:volley?4:3]
let dist=isServe?5.75:drop?2.7:clamp((slice?8.1:9.9)-depth*1.25,5,11.35)
let x=isServe?dir*edge*(2.15+aim*dir*edge*1.6):aim*(3.05+.77*quality)
let spread=(100-skill)*.023+(1-quality)*.57+min(1.4,max(0,rally-5)*.08)
if(cpu(i)&&!isServe&&Math.random()<[.12,.065,.035,.012][level]+max(0,rally-10)*.013)x=Math.sign(x||1)*4.85; x+=spread*(Math.random()*2-1);dist+=spread*(Math.random()*2-1)*.66
if(!fore&&!isServe&&p.spec[2]===1)x*=.97
let z=dir*dist,d=hypot(x-b.x,z-b.z),speed=isServe?21+(a[0]-80)*.23+quality*4:15.5+(a[1]-80)*.21+quality*4.7+(smash?5:0)+(volley?(a[4]-85)*.15:0)
if(isServe)speed*=[1.065,1,.92][p.spec[0]]
else if(kind===1&&fore)speed*=[1.055,.965,1][p.spec[1]]
let T=max(.42,d/speed)*(lob?1.68:drop?1.45:slice?1.22:1),g=lob?17:slice?16:spin?31:22
let u=abs(b.z/(z-b.z))
if(u>0&&u<1)g=max(g,2*(1.12-b.h*(1-u))/(T*T*u*(1-u)))
Object.assign(b,{spin,curve,vx:(x-b.x)/T-curve*T*.5,vz:(z-b.z)/T,vh:g*T/2-b.h/T,g,tx:x,tz:z,remain:T,bounce:0,to:1-i,kind,isServe,age:0})
p.motion=isServe?0:fore?1:2;p.over=smash;p.anim=0;p.slice=slice
p.meet=[(b.x-p.x)*-dir*(p.spec[3]?-1:1),b.h,(b.z-p.z)*-dir]
p.contact=b.h;p.side=b.x>p.x?1:-1;p.swing=.54;p.high=isServe||smash;p.charge=p.ready=0
let opp=players[1-i];opp.delay=[.46,.31,.20,.12][level]+Math.random()*.13;opp.error=(Math.random()-.5)*[1.9,1.35,.95,.55][level]
rally++;stats.best=max(stats.best,rally);trail=[];impact(big)
if(!cpu(i))show(isServe?Math.round(speed*3.6)+' KM/H':smash?'SMASH':volley?'VOLLEY':big?(spin?'HEAVY TOPSPIN':fore?'FOREHAND':'BACKHAND'):drop?'DROP':lob?'LOB':slice?'SLICE':'DRIVE',.4)

state='live'}
function move(p,x,z,dt,i,mul=1){
let speed=(5.5+(p.r.a[2]-75)*.105)*mul*max(.58,1-max(0,rally-4)*.032),k=min(1,speed*dt/(hypot(x,z)||1))
p.dz=z*k/dt;p.dx=x*k/dt;p.x=clamp(p.x+x*k,-7.1,7.1);p.z=(i?-1:1)*clamp(abs(p.z+z*k),1.1,i?15:13.65);p.run=min(1,hypot(x,z)*k/dt/5);p.step+=dt*[14,11,16][p.spec[4]]*p.run}
function play(dt){
timer+=dt;flash-=dt;shake=max(0,shake-dt*23);let b=ball
for(let p of players)p.swing=max(0,p.swing-dt)
particles=particles.filter(a=>{a.p[0]+=dt*a.x;a.p[1]+=dt*a.y;return (a.t-=dt)>0})
if(state==='point'){if(timer>1.6)winner<0?serve():finish();return}
if(state==='ready'){
let p=players[server],v=control(server),ai=cpu(server)
if(ai?timer>1.1:v.shot&&timer>.15){tape=[];state='toss';timer=0;p.released=false;p.accuracy=1}
return}
if(state==='toss'){
let p=players[server],v=control(server),ai=cpu(server)
let d=serveTime(p),vtime=timer/d,hand=p.spec[3]?-1:1,sg=server?-1:1
let w=clamp(vtime,0,1)
b.x=p.x+sg*hand*lerp(-.24,.17,w);b.z=p.z-sg*lerp(.38,.255,w)
b.h=lerp(1.08,2.64,w)+sin(w*PI)*[.51,1.15,.8][p.spec[0]]
if(!v.shot&&!p.released){p.released=true;p.releasedAt=vtime;p.accuracy=clamp(1-abs(vtime-[.79,.64,.72][p.spec[0]])*1.14,.38,1)}
if(vtime>=1)strike(server,1,ai?Math.random()*2-1:v.x,0,ai?.55+level*.12:p.released?p.accuracy:.66,true)
return}
if(state!=='live')return
b.age+=dt;b.remain-=dt;b.x+=b.vx*dt+.5*b.curve*dt*dt;b.vx+=b.curve*dt;b.z+=b.vz*dt;b.h+=b.vh*dt-b.g*dt*dt/2;b.vh-=b.g*dt
if(b.h<=0){
if(b.bounce)return point(1-b.to,'WINNER')
if(abs(b.tx)>4.115||abs(b.tz)>(b.isServe?6.4:11.88))return point(b.to,'OUT')
b.h=0;b.bounce=1;b.curve=0;b.vh=clamp(-b.vh*.61,4.6,7.1)*[1,1.14,.84][surf]*(b.spin?1.19:1);b.g=19
let retain=[.68,.56,.79][surf]*(b.kind===4?.47:b.kind===2?.9:1);b.vx*=retain;b.vz*=retain;sound(121,.15,.2,47)}
if(abs(b.z)>17||abs(b.x)>10)return point(1-b.to,'WINNER')
for(let i of [0,1]){
let p=players[i],v=control(i),ai=cpu(i),incoming=b.to===i,sign=i?-1:1
p.delay-=dt
if(incoming&&b.age<.07)p.side=b.tx>p.x?1:-1;let shot=ai?1:v.shot
if(shot&&incoming){p.kind=shot;p.ready=.24;p.charge=min(.86,p.charge+dt)}else p.ready-=dt
let auto=incoming&&(ai?p.delay<=0:p.ready>0)
if(auto){
let z=sign*min(12.8,abs(b.tz)+(b.kind===4?.95:b.isServe?4.85:1.65))
if(abs(p.z)<abs(b.tz)-1&&!b.isServe&&b.kind!==3&&abs(p.z)>1&&b.h<2.5&&abs(p.z)<7)z=p.z
let ft=(z-b.z)/b.vz,x=b.x+b.vx*ft+.5*b.curve*min(ft,b.remain>0?b.remain:0)**2
move(p,x-p.x+(ai?p.error:0)-p.side*.76,z-p.z,dt,i,ai?[.56,.7,.87,1.02][level]:1.04)
}else if(ai)move(p,-p.x, -10.7-p.z,dt,i,p.spec[4]===2?.46:.37)
else if(shot&&!incoming)move(p,-p.x,sign*10.8-p.z,dt,i,p.spec[4]===2?.61:.48);else move(p,v.x*5,v.z*5,dt,i)
if(!incoming||!auto||b.z*sign<.45||b.h>2.68||b.isServe&&!b.bounce)continue
let reach=(ai?1.12:1.29)+(sideOf(p,i)<0&&!p.spec[2]?.105:0)+(p.spec[4]===1?.055:0)+(p.r.a[2]-80)*.012+(b.bounce?0:(p.r.a[4]-80)*.014)
let dx=abs(p.x-b.x),dz=(b.z-p.z)*sign
if(dz<-.48||dz>.55||dx>reach||b.h<.34)continue
let q=clamp(.34+p.charge*.85-.32*dx/reach+.12*(abs(dz)<.52),.15,1)
let aim=v.x,kind=p.kind,depth=v.z*sign
if(ai){
let r=Math.random(),other=players[0]
aim=(Math.random()<.28+level*.17?(other.x>0?-1:1):Math.random()<.5?-1:1)*(.56+Math.random()*.44)
kind=abs(other.z)<6&&r<.65?3:r<.06+level*.025?4:r<.26?2:1
depth=Math.random()*2-1;q*=.59+level*.13}
strike(i,kind,aim,depth,q);break}}

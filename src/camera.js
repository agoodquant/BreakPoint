function ring(x,z,r,col){
for(let j=0;j<40;j++){
let a=j*PI/20,b=a+PI/20
face([x+r*cos(a),.014,z+r*sin(a)],[x+r*cos(b),.014,z+r*sin(b)],[x+(r+.034)*cos(b),.014,z+(r+.034)*sin(b)],[x+(r+.034)*cos(a),.014,z+(r+.034)*sin(a)],col,3)}}
function frame(t){
let intro=state==='menu',eye,look,zoom
if(intro){
;[eye,look,zoom]=exhibit(t)
}else{
follow+=((players[0].x*.54+clamp(ball.x,-6,6)*.22)-follow)*.065
let wobble=shake*.004*sin(t*130)
eye=[[follow,9.1+wobble,23.8],[follow*.8,5.3+wobble,20.6],[follow*.5,13.7,25]][cam]
look=[[follow*.48,0,4],[follow*.45,.4,5.1],[follow*.4,0,3.4]][cam];zoom=[2.37,2.48,2.12][cam]
if(movie){
 let k=movie.target,p=players[k],sg=k?-1:1
 let cut=tape[movie.hit],f=cut.players[k],dir=f.side
 let near=movie.hit>0&&abs(movie.index-movie.hit)<min(91,tape.length*.38)
 if(near){
 let d=clamp((movie.index-movie.hit)/85,-1,1),height=f.motion===0?1.34:1.021
 let face=sg*(f.spec[3]?-1:1)
 eye=[p.x+dir*(2.86+d*.48),1.25+d*.26,p.z+sg*(3.39-d*.62)]
 look=[p.x+dir*.18,height,p.z-sg*.16];zoom=2.42}}
for(let i of [0,1]){
let p=players[i];athlete(p,i,t,false)
if(!movie&&!cpu(i)&&p.ready>0&&state==='live'){
let y=2.16,w=p.charge/.86*.95
block(p.x,y,p.z,.99,.068,.04,dark);block(p.x-.475+w/2,y,p.z+.026,w,.041,.024,i?red:lime,3)}}
let b=ball,pt=[b.x,max(.08,b.h),b.z]
if(state==='ready')pt=add(players[server].hold,[0,.021,-.035])
if(state==='live'){
if(!movie&&!b.bounce)ring(b.tx,b.tz,.32+.07*sin(12*t),0xfffbbb)
trail.push(pt);if(trail.length>5)trail.shift()
for(let j=1;j<trail.length;j++)rod(trail[j-1],trail[j],.008*j,0xe3ed78,3)}

let radius=clamp(hypot(...sub(pt,eye))*.00325,.052,.112)
oval(pt,radius,radius,radius,0xedff0f,9,14)
$('timing').hidden=!!movie||state!=='toss'||cpu(server)
if(!$('timing').hidden){
 let p=players[server],idx=p.spec[0],at=[.79,.64,.72][idx]
 $('serveLabel').textContent=p.released?(p.accuracy>.88?'PERFECT RELEASE':'RELEASED'):'RELEASE IN GREEN'
 $('zone').style.left=(at-.1)*100+'%'
 $('tick').style.left=100*(p.released?p.releasedAt:clamp(timer/serveTime(p),0,1))+'%'
}
$('call').textContent=flash>0?msg:''
$('call').style.fontSize=state==='point'?'60px':'32px'
$('call').style.top=state==='point'?'36%':'10%'
$('cue').textContent=state==='ready'?(cpu(server)?'CPU serving　 •　 Hold a shot to return':(server?'P2　 F':'P1　 SPACE')+'　 Serve　 /　 Release at the peak'):state==='toss'?techniques[0][players[server].spec[0]+1].toUpperCase():state==='point'?'Rally　 /　 '+rally+' shots':'RALLY　'+rally+'　　 SPACE Drive　 X Slice　 C Lob　 V Drop　 •　 B Camera　 R Replay'}
upload(actors,true)
let fw=unit(sub(look,eye)),right=unit(cross(fw,up))
vec('nearP',intro?[0,0,10.75]:[players[0].x,0,players[0].z]);vec('farP',intro?[0,0,-31]:[players[1].x,0,players[1].z])
vec('eye',eye);vec('fw',fw);vec('rightV',right);vec('upV',cross(right,fw));gl.uniform1f(u('zoom'),zoom)
gl.bindTexture(gl.TEXTURE_2D,dummy);gl.bindFramebuffer(gl.FRAMEBUFFER,fb)
gl.viewport(0,0,2048,2048);num('pass',1);gl.clear(gl.DEPTH_BUFFER_BIT);render(furniture);render(actors)
gl.bindFramebuffer(gl.FRAMEBUFFER,null);gl.bindTexture(gl.TEXTURE_2D,tex)
gl.viewport(0,0,canvas.width,canvas.height);gl.clearColor(.44,.68,.85,1)
gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);num('pass',0)
render(arena);render(furniture);render(actors);gl.enable(gl.BLEND);gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);render(extras);gl.disable(gl.BLEND)}
function camera(){cam=(cam+1)%3;$('camera').textContent=['Broadcast','Courtside','High view'][cam]+'　B'}
$('camera').onclick=camera

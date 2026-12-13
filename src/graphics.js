const canvas=$('view'),gl=canvas.getContext('webgl2',{antialias:true,alpha:false})
if(!gl){$('menu').innerHTML='<h2>WebGL 2 required</h2><p>Open this game in an up-to-date browser with hardware acceleration enabled.</p>';throw Error('WebGL 2 unavailable')}
const {sin,cos,abs,min,max,hypot,PI}=Math,clamp=(x,a,b)=>max(a,min(b,x)),colors=['#d6ff3c','#ff846f']
let surf=0,seed=43,cam=0,follow=0
const rand=()=>((seed=seed*16807%2147483647)/2147483647)
const add=(a,b)=>[a[0]+b[0],a[1]+b[1],a[2]+b[2]],sub=(a,b)=>[a[0]-b[0],a[1]-b[1],a[2]-b[2]],mul=(a,f)=>[a[0]*f,a[1]*f,a[2]*f],unit=a=>mul(a,1/(hypot(...a)||1)),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],mix=(a,b,t)=>add(a,mul(sub(b,a),t)),up=[0,1,0]
const vs=`#version 300 es
precision highp float; precision highp int;
layout(location=0) in vec3 pos;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 tint;
layout(location=3) in float material;
uniform vec3 eye,fw,rightV,upV,sun;
uniform float zoom;
uniform int pass;
out vec3 P,N,C;
flat out int M;
out vec3 shadowCoord;
void main(){
 P=pos;N=normal;C=tint;M=int(material+.5);
 vec2 uv=(pos.xz-sun.xz*pos.y/sun.y)/vec2(12.,19.);
 shadowCoord=vec3(uv*.5+.5, .92-pos.y*.085);
 if(pass==1){gl_Position=vec4(uv,shadowCoord.z*2.-1.,1.);return;}
 vec3 d=pos-eye;float z=dot(d,fw);
 gl_Position=vec4(dot(d,rightV)*zoom/1.6,dot(d,upV)*zoom,1.002*z-.16,z);
}`
const fs=`#version 300 es
precision highp float; precision highp int;
in vec3 P,N,C,shadowCoord;
flat in int M;
uniform vec3 eye,sun,base,outer,sky;
uniform int pass,surface,night;
uniform vec3 nearP,farP;
uniform highp sampler2DShadow depthMap;
out vec4 frag;
float noise2(vec2 v){vec3 p=fract(vec3(v.xyx)*.1031);p+=dot(p,p.yzx+33.33);return fract((p.x+p.y)*p.z);}
float stripe(float x,float w){float a=max(.001,fwidth(x)*.65);return 1.-smoothstep(w-a,w+a,abs(x));}
void main(){
 if(pass==1){frag=vec4(1.);return;}
 vec3 col=C,n=normalize(N),v=normalize(eye-P),l=normalize(sun);
 float dist=length(P-eye);
 if(M==1){
  vec2 a=abs(P.xz);
  col=(a.x<5.485&&a.y<11.885)?base:outer;
  float line=max(stripe(a.y-11.885,.05)*step(a.x,5.51),max(stripe(a.x-5.485,.026),stripe(a.x-4.115,.026))*step(a.y,11.91));
  line=max(line,max(stripe(a.y-6.40,.026)*step(a.x,4.14),stripe(a.x,.026)*max(step(a.y,6.4),step(11.76,a.y)*step(a.y,11.9))));
  float grain=noise2(floor(P.xz*125.))-.5;
  col*=1.+grain*(surface==1?.16:.065);
  if(surface==2)col*=.94+.09*mod(floor(P.z/1.8),2.);
  if(surface==1)col+=.038*sin(3.*P.z+sin(P.x*3.))*smoothstep(8.,11.,a.y);
  col=mix(col,vec3(.99,.99,.96),line);
  col*=1.-.23*smoothstep(8.5,11.6,a.x);
 }
 if(M==2){
  vec2 g=P.xy*17.;vec2 f=abs(fract(g)-.5);
  float wire=max(1.-smoothstep(.025,.025+fwidth(g.x)*.25,f.x),1.-smoothstep(.025,.025+fwidth(g.y)*.25,f.y));
  float density=mix(wire,.39,smoothstep(.17,.51,max(fwidth(g.x),fwidth(g.y))));frag=vec4(.025,.065,.105,clamp(density,.11,.79));return;
 }
 if(M==3){frag=vec4(col,1.);return;}
 if(M==4&&night==1){
  vec3 b=mix(vec3(.125,.215,.36),vec3(.014,.035,.105),smoothstep(-.05,.36,-v.y));
  frag=vec4(b,1.);return;
 }
 if(M==4){float h=clamp(-v.y*2.+.05,0.,1.);vec3 s=mix(vec3(1.,.83,.68),sky,sqrt(h));float d=max(0.,dot(-v,l));frag=vec4(s+vec3(1.,.8,.5)*pow(d,26.),1.);return;}
float vis=1.;
 if(all(greaterThan(shadowCoord.xy,vec2(.002)))&&all(lessThan(shadowCoord.xy,vec2(.998)))){
  vis=0.;
  float bias=.0013+.0024*(1.-abs(dot(n,l)));
  for(int i=-1;i<=1;i++)for(int j=-1;j<=1;j++)
    vis+=texture(depthMap,shadowCoord+vec3(float(i)/2048.,float(j)/2048.,-bias))/9.;
 }
 vec2 a=abs(P.xz);
 float ledge=abs(P.x-1.6*P.y*l.x+2.1*P.z*.053);
 float canopy=smoothstep(7.8,8.14,ledge+P.z*.132-1.4*sin(P.z*.17));
 if(M==1){
  float seam=abs(fract((P.z+.21)*.45)-.5);
  float edge=smoothstep(10.7,12.,a.x)+smoothstep(17.,19.,a.y);
  col*=1.-.29*edge;
  float worn=exp(-pow(abs(a.y-11.86)*.69,2.))*exp(-.036*P.x*P.x);
  float wear=smoothstep(.35,.9,noise2(floor(P.xz*64.)))*worn;
  if(surface==2)col=mix(col,vec3(.58,.46,.28),wear*.85);
  if(surface==1)col*=1.-wear*.22;
  col+=.04*pow(max(0.,dot(v,reflect(-l,n))),5.);
  float netShadow=abs(P.z+(P.x*.0+.93)*l.z/l.y);
  if(a.x<6.38&&P.z>0.&&P.z<.93*abs(l.z)/l.y)col*=.91;
  if(a.x<6.38)col*=1.-.23*(1.-smoothstep(.008,.055,netShadow));
 }
 if(M==1){
  float ao=exp(-3.7*dot(P.xz-nearP.xz,P.xz-nearP.xz))+exp(-3.7*dot(P.xz-farP.xz,P.xz-farP.xz));
  col*=1.-.235*ao;
 }
 if(M==7){
  vis*=.67*smoothstep(.2,.95,fract((P.y-.29)*1.92308))+.21;
  col*=.87+.09*sin(9.*P.x+P.z*7.);
 }
 if(M==8){col*=.76+.23*noise2(floor(P.xy*400.));}
 if(M==9){
  vec3 b=normalize(N);
  float seam=abs(b.x-.5*cos(3.14159*b.y));
  frag=vec4(mix(vec3(.88,1.,.025),vec3(1.),1.-smoothstep(.025,.085,seam))*(.83+.27*max(0.,dot(n,l))),1.);
  return;
 }
 if(M==10&&night==1){
  float win=step(.36,fract(P.x*2.4))*step(.31,fract(P.y*1.17));
  float shine=noise2(floor(P.xy*vec2(2.4,1.17)));
  frag=vec4(vec3(.042,.081,.146)+vec3(.88,.72,.47)*win*step(.76,shine)*shine,1.);return;}
 if(M==10){
  float glass=step(.2,fract(P.x*2.4))*step(.22,fract(P.y*1.17));
  col=mix(vec3(.28,.39,.48),vec3(.55,.68,.75)+.13*sin(floor(P.x*2.4)*.94),glass);
 }
 if(M==11){col*=.89+.07*fract(P.y*1.923);}
 if(M==7||M==11)vis*=.82-.57*smoothstep(2.,5.,P.y);
 else vis*=1.-canopy*.87;
 float diffuse=max(0.,dot(n,l));
 float rim=pow(clamp(1.-dot(n,v),0.,1.),3.);
 vec3 light=vec3(.37,.445,.57)+n.y*.115+vec3(.655,.586,.477)*diffuse*vis;
 if(M==5){
  light=vec3(.51,.42,.42)+n.y*.081+vec3(.67,.62,.55)*clamp((dot(n,l)+.25)*.8,0.,1.)*vis;
  col+=vec3(.14,.069,.04)*rim;
 }
 if(night==1){
 vec3 l1=normalize(vec3(10.,14.,-10.)-P);
 vec3 l2=normalize(vec3(-10.,14.,8.)-P);
 vec3 l3=normalize(vec3(10.,14.,12.)-P);
 float spots=.34*max(dot(n,l1),0.)+.32*max(dot(n,l2),0.)+.37*max(dot(n,l3),0.);
 light=(vec3(.24,.285,.345)+vec3(.96,1.,1.06)*spots)*(.58+.42*vis);
 if(M==1)light*=1.125-.56*smoothstep(6.,12.,a.x)-.31*smoothstep(14.,20.,a.y);
 if(M==7||M==11)light*=.74-.51*smoothstep(2.,6.2,P.y);
 if(M==5)light+=vec3(.164,.09,.02);
 if(M==0&&(a.x>11.6||a.y>18.5))light*=.56;
 }
 col*=light;
 if(M==5||M==8)col+=.064*rim+vec3(1.,.84,.68)*pow(max(0.,dot(n,normalize(l+v))),32.)*.132*vis;
 if(M==6){
  float weave=noise2(floor(P.xz*260.+P.y*480.));
  col*=.945+.076*weave;
  col+=rim*vec3(.115,.15,.17);
 }
 float fog=smoothstep(18.,86.,dist)*.46;
 col=mix(col,night==1?vec3(.105,.15,.226):vec3(.78,.84,.91),fog);
 if(night==1&&M==6)col+=vec3(.06,.104,.167)*rim;
 col=col*(1.052-.095*col)+.009;
 frag=vec4(col,1.);
}`
const program=gl.createProgram()
for(let [kind,src] of [[gl.VERTEX_SHADER,vs],[gl.FRAGMENT_SHADER,fs]]){
let sh=gl.createShader(kind);gl.shaderSource(sh,src);gl.compileShader(sh);if(!gl.getShaderParameter(sh,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(sh));gl.attachShader(program,sh)}
gl.linkProgram(program);if(!gl.getProgramParameter(program,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(program));gl.useProgram(program)
let loc={},u=k=>loc[k]??=gl.getUniformLocation(program,k),vec=(k,v)=>gl.uniform3fv(u(k),v),num=(k,v)=>gl.uniform1i(u(k),v)
const dummy=gl.createTexture();gl.bindTexture(gl.TEXTURE_2D,dummy);gl.texStorage2D(gl.TEXTURE_2D,1,gl.DEPTH_COMPONENT24,1,1);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_COMPARE_MODE,gl.COMPARE_REF_TO_TEXTURE);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST)
const tex=gl.createTexture(),fb=gl.createFramebuffer()
gl.bindTexture(gl.TEXTURE_2D,tex);gl.texStorage2D(gl.TEXTURE_2D,1,gl.DEPTH_COMPONENT24,2048,2048)
for(let [p,v] of [[gl.TEXTURE_COMPARE_MODE,gl.COMPARE_REF_TO_TEXTURE],[gl.TEXTURE_COMPARE_FUNC,gl.LEQUAL],[gl.TEXTURE_MIN_FILTER,gl.LINEAR],[gl.TEXTURE_MAG_FILTER,gl.LINEAR],[gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE],[gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE]])gl.texParameteri(gl.TEXTURE_2D,p,v)
gl.bindFramebuffer(gl.FRAMEBUFFER,fb);gl.framebufferTexture2D(gl.FRAMEBUFFER,gl.DEPTH_ATTACHMENT,gl.TEXTURE_2D,tex,0)
gl.drawBuffers([gl.NONE]);gl.readBuffer(gl.NONE);gl.bindFramebuffer(gl.FRAMEBUFFER,null)
gl.enable(gl.DEPTH_TEST)
let V=[],I=[],cache={}
function rgb(col){return cache[col]??=[(col>>16)/255,((col>>8)&255)/255,(col&255)/255]}
function vertex(p,n,col,m){V.push(...p,...n,...rgb(col),m)}
function face(a,b,d,e,col,m=0){
let n=unit(cross(sub(b,a),sub(d,a))),j=V.length/10
for(let v of [a,b,d,e])vertex(v,n,col,m)
I.push(j,j+1,j+2,j,j+2,j+3)}
function block(x,y,z,w,h,d,col,m=0){
let a=x-w/2,b=x+w/2,f=z+d/2,k=z-d/2,r=y-h/2,s=y+h/2
face([a,r,f],[b,r,f],[b,s,f],[a,s,f],col,m);face([b,r,k],[a,r,k],[a,s,k],[b,s,k],col,m)
face([a,r,k],[a,r,f],[a,s,f],[a,s,k],col,m);face([b,r,f],[b,r,k],[b,s,k],[b,s,f],col,m)
face([a,s,f],[b,s,f],[b,s,k],[a,s,k],col,m);face([a,r,k],[b,r,k],[b,r,f],[a,r,f],col,m)}
function loft(a,b,rings,col,m=0,sides=12,axis=null){
let dir=unit(sub(b,a)),x=axis||unit(cross(dir,abs(dir[1])>.96?[0,0,1]:up)),z=cross(x,dir),len=hypot(...sub(b,a))||1
for(let j=0;j<rings.length;j++){
let [t,w,h=w]=rings[j],center=mix(a,b,t),lo=rings[max(j-1,0)],hi=rings[min(rings.length-1,j+1)],slope=(lo[1]-hi[1])/((hi[0]-lo[0])*len),start=V.length/10
for(let k=0;k<sides;k++){
let q=k*PI*2/sides,c=cos(q),s=sin(q),n=unit(add(add(mul(x,c),mul(z,s*w/(h||1))),mul(dir,slope)))
vertex(add(center,add(mul(x,w*c),mul(z,h*s))),n,col,m)
if(j){let l=start+k,r=start+(k+1)%sides;I.push(l-sides,l,r,r,r-sides,l-sides)}}}}
function rod(a,b,r,col,m=0,n=7){loft(a,b,[[0,r],[1,r]],col,m,n)}
function oval(p,w,h,d,col,m=0,n=12){
let rings=[],count=max(4,n>>1)
for(let i=0;i<=count;i++){let a=i*PI/count;rings.push([.5-.5*cos(a),w*sin(a),d*sin(a)])}
loft(add(p,[0,-h,0]),add(p,[0,h,0]),rings,col,m,n)}
function mesh(){return {v:gl.createBuffer(),i:gl.createBuffer()}}
let arena=mesh(),actors=mesh(),extras=mesh(),furniture=mesh()
function upload(o,dynamic=false){
gl.bindBuffer(gl.ARRAY_BUFFER,o.v);gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(V),dynamic?gl.DYNAMIC_DRAW:gl.STATIC_DRAW)
gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,o.i);gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,new Uint32Array(I),dynamic?gl.DYNAMIC_DRAW:gl.STATIC_DRAW)
o.count=I.length;V.length=I.length=0}
function render(o){
gl.bindBuffer(gl.ARRAY_BUFFER,o.v);gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,o.i)
for(let j=0;j<4;j++){gl.enableVertexAttribArray(j);gl.vertexAttribPointer(j,j===3?1:3,gl.FLOAT,false,40,12*j)}
gl.drawElements(gl.TRIANGLES,o.count,gl.UNSIGNED_INT,0)}

cbuffer Game : register(b0) {
 row_major float4x4 viewProj;
 float4 eye, sun, settings, home, away, ballPos, landing, draw, travel, mark;
}
Texture2D<float> shadowMap : register(t0);
Texture2D<float4> scene : register(t1);
Texture2D<float4> hud : register(t2);
SamplerState bilinear : register(s0);
SamplerComparisonState shadowSampler : register(s1);
struct Input {float3 p:POSITION; float3 n:NORMAL; float4 c:COLOR;};
struct Output {float4 clip:SV_POSITION; float3 p:TEXCOORD0;float3 n:TEXCOORD1;float3 c:TEXCOORD2;};
float3 shadowAt(float3 p){
 float2 ground=p.xz-p.y*sun.xz;
 return float3(ground/float2(12.8,19.5),.96-p.y*.078);
}
Output VS(Input i){
 Output v;
 float3 pos=i.p,n=i.n;
 if(draw.x==4 || draw.x==5){
  float4 basePos=draw.x==4?home:away;
  pos.xz*=basePos.w;n.xz*=basePos.w;
  pos+=basePos.xyz;
 }else if(draw.x==6)pos=ballPos.xyz+i.p*ballPos.w;
 if(draw.x>=8){float delta=(draw.x-7)*.103;pos=ballPos.xyz-delta*travel.xyz+i.p*ballPos.w*(.88-.52*delta);}
 if(draw.x==0 && pos.y>2.6 && pos.y<8 && abs(pos.z)<28){
   float seat=floor(pos.x*1.7)+floor(pos.z*1.7)*8;
   pos.y+=.019*sin(settings.x*2.3+seat*.51)+.15*mark.w*max(0,sin(settings.x*6.3+seat*.56));
 }
 v.p=pos;v.n=n;v.c=i.c.rgb;
 v.clip=draw.y>.5?float4(shadowAt(pos),1):mul(float4(pos,1),viewProj);
 return v;
}
float random2(float2 q){
 float3 p=frac(q.xyx*float3(.123,.132,.116));
 p+=dot(p,p.yzx+33.3);
 return frac((p.x+p.y)*p.z);
}
float stripe(float v,float halfWidth){
 float edge=max(fwidth(v)*.64,.0007);
 return 1-smoothstep(halfWidth-edge,halfWidth+edge,abs(v));
}
float visibility(float3 p,float sunDot){
 float3 s=shadowAt(p);float2 uv=s.xy*float2(.5,-.5)+.5;
 if(any(abs(s.xy)>.999))return 1;
 float vis=0;
 [unroll]for(int j=-1;j<=1;j++)[unroll]for(int k=-1;k<=1;k++)
  vis+=shadowMap.SampleCmpLevelZero(shadowSampler,uv+float2(j,k)/2048,s.z-.0014-.001*(1-abs(sunDot)));
 return vis/9;
}
float3 floorColor(float3 p){
 float2 a=abs(p.xz);
 float3 inner=float3(.114,.347,.613),edge=float3(.148,.445,.477);
 if(settings.y==1){inner=float3(.737,.312,.158);edge=float3(.79,.408,.256);}
 if(settings.y==2){inner=float3(.278,.51,.318);edge=float3(.185,.42,.263);}
 float3 c=(a.x<5.485&&a.y<11.885)?inner:edge;
 float area=1-smoothstep(11.885,11.907,a.y);
 float paint=max(stripe(a.y-11.885,.05)*(1-smoothstep(5.47,5.52,a.x)),area*max(stripe(a.x-5.485,.028),stripe(a.x-4.115,.028)));
 paint=max(paint,max(stripe(a.y-6.4,.029)*step(a.x,4.125),stripe(p.x,.026)*max(step(a.y,6.4),step(11.75,a.y)*area)));
 float grain=random2(floor(p.xz*132))-.5;
 float worn=exp(-.42*(a.y-11.84)*(a.y-11.84)-.046*a.x*a.x);
 c*=1+grain*(settings.y==0?.073:.165);
 if(settings.y==2){
    c*=.927+.086*step(.5,frac(p.z/3.65));
    c=lerp(c,float3(.71,.576,.342),worn*(.53+grain*.7));
 }
 if(settings.y==1)c+=(.06*grain+.024*sin(8*p.x+sin(p.z*3)))*worn;
 c=lerp(c,float3(.964,.977,.982),paint);
 c*=1-.21*(exp(-4*dot(p.xz-home.xz,p.xz-home.xz))+exp(-4*dot(p.xz-away.xz,p.xz-away.xz)));
 if(abs(p.x)<6.37&&p.z<=0&&p.z>-.936*sun.z)c*=.9;
 c*=1-.36*smoothstep(10.6,12,a.x)-.38*smoothstep(16.2,19,a.y);
 float target=stripe(distance(p.xz,landing.xy)-.315,.022)*landing.z;
 float scuff=length((p.xz-mark.xy)*float2(1.9,1.0));
 float dust=exp(-32*scuff*scuff)*saturate(1-mark.z*.85);
 if(settings.y==1)c+=float3(.168,.154,.124)*dust*(.4+.6*grain);
 float contact=stripe(distance(p.xz,mark.xy)-(.085+.47*mark.z),.024)*(1-smoothstep(0,.29,mark.z));
 return lerp(c,float3(1,.97,.58),saturate(target*.84+contact*.81));
}
float4 PS(Output v):SV_TARGET{
 float3 p=v.p,n=normalize(v.n),c=v.c,l=normalize(sun.xyz),toEye=normalize(eye.xyz-p);
 float d=distance(eye.xyz,p);float2 a=abs(p.xz);
 float night=sun.w;
 float ndl=dot(n,l),rim=pow(saturate(1-dot(toEye,n)),3);
 if(draw.x>=8)return float4(.97,1,.56,.195*(1-(draw.x-7)*.103));
 if(draw.x==1)c=floorColor(p);
 if(draw.x==7){
   float2 cell=p.xy*15.5;
   float2 w=abs(frac(cell)-.5);
   float2 wire=1-smoothstep(.03,.03+fwidth(cell)*.18,w);
   float amount=lerp(max(wire.x,wire.y),.318,smoothstep(.15,.45,fwidth(cell).x));
   
   return float4(.025,.05,.108,clamp(amount,.09,.78));
 }
 if(draw.x==6){
   float seam=abs(n.x-.42*cos(n.y*3.15));
   return float4(lerp(float3(1.15,1.24,.06),1.15,1-smoothstep(.032,.08,seam))*(.89+.2*ndl),d);
 }
 float vis=visibility(p,ndl);
 float canopy=smoothstep(7.7,8.15,abs(p.x-.91*p.y*sun.x)+.16*p.z+1.04*sin(-p.z*.173));
 bool crowd=draw.x==0&&p.y>=2&&p.y<8.5&&p.z<30;
 bool actor=draw.x==4||draw.x==5;
 float3 illumination=float3(.389,.451,.57)+.093*n.y+float3(.708,.604,.486)*saturate(ndl)*vis*(1-canopy*.81);
 if(night>.5){
    float key=saturate(dot(n,normalize(float3(11,16,12)-p)));
    float fill=saturate(dot(n,normalize(float3(-12,14,-8)-p)));
    float top=saturate(dot(n,normalize(float3(9,13,-11)-p)));
    illumination=(float3(.267,.325,.41)+float3(.32,.31,.283)*key+.41*fill+.298*top)*(.59+.41*vis);
    if(draw.x==1)illumination*=1.14-.58*smoothstep(5.5,13,a.x)-.36*smoothstep(11,19,a.y);
 }
 if(crowd){
    illumination*=lerp(.88,.63,night)*(1-.525*smoothstep(2.3,6,p.y));
    c*=.93+.054*sin(p.x*5.1+p.z*7.3);
    if(night>.5 && random2(floor(p.xz*1.9))>.994&&sin(settings.x*4+p.x*81)> .97)c+=2;
 }
 if(draw.x==0&&p.y<2&&settings.y>0&&c.r<.13&&c.b>.18)c=float3(.045,.17,.127);
 if(actor){
    bool skin=c.r>c.g*1.17&&c.g>c.b*1.13;
    if(skin)illumination+=float3(.126,.035,.01);
    float grain=random2(floor(p.xz*360+p.y*237));
    c*=.966+.061*grain;
    c+=rim*float3(.061,.081,.093);
    c+=.13*vis*pow(saturate(dot(n,normalize(l+toEye))),32);
 }
 if(draw.x==0&&p.z>30){
    float windows=step(.29,frac(p.x*2))*step(.34,frac(p.y*1.24));
    float glow=step(.79,random2(floor(p.xy*float2(2,1.24))));
    c=lerp(.33+.27*windows,float3(.04,.073,.139)+glow*windows*float3(1,.72,.32),night);
 }
 float3 col=c*illumination;
 if(draw.x==0&&p.y<2&&max(c.r,c.g)>.78)col=c*1.17;
 if(draw.x==0&&p.y>9.75&&c.r>.93)col=c*1.8;
 if(draw.x==2&&p.y<.018&&a.y>13)col=c*.94;
 float mist=smoothstep(17,78,d)*.53;
 col=lerp(col,lerp(float3(.765,.843,.922),float3(.105,.14,.22),night),mist);
 return float4(col,d);
}
struct Pixel {float4 clip:SV_POSITION;float2 uv:TEXCOORD;};
Pixel Full(uint id:SV_VertexID){
 Pixel o;o.uv=float2((id<<1)&2,id&2);o.clip=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;
}
float4 Finish(Pixel input):SV_TARGET{
 float2 uv=input.uv,px=draw.zw;
 float4 here=scene.SampleLevel(bilinear,uv,0);
 float blur=eye.w>0?saturate((here.w-eye.w-.8)*.123):0;
 float3 color=here.xyz;
 float3 bloom=0;
 [unroll]for(int j=0;j<12;j++){
    float2 q=float2(cos(j*2.4),sin(j*2.4))*sqrt(j+1);
    float4 sampleColor=scene.SampleLevel(bilinear,uv+q*px*(.231+blur*1.42),0);
    float3 tap=sampleColor.xyz;
    if(blur>.06&&sampleColor.w<eye.w+.3)tap=here.xyz;
    color+=tap;
    bloom+=max(0,tap-.92);
 }
 color=lerp(here.xyz,color/13,.57+.43*blur)+.032*bloom;
 float2 dc=uv-.5;
 color*=1.058-.45*dot(dc,dc);
 color=(color-.37)*1.055+.375;
 color+=float3(.018,.009,-.004)*(1-sun.w);
 float4 ui=hud.SampleLevel(bilinear,uv,0);
 return float4(saturate(color)*(1-ui.w)+ui.rgb,1);
}

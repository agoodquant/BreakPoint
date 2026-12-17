cbuffer Scene : register(b0)
{
    row_major float4x4 Camera;
    row_major float4x4 Solar;
    float4 Eye;
    float4 NearFoot;
    float4 FarFoot;
    float4 Ball;
    float4 Mode;
};
Texture2D<float> Shadow : register(t0);
Texture2D<float4> Skin : register(t1);
Texture2D<float4> Felt : register(t2);
Texture2D<float4> Grit : register(t3);
SamplerComparisonState ShadowFilter : register(s0);
SamplerState Cloth : register(s1);

struct Vertex
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR;
    float2 uv : TEXCOORD;
};
struct Projected
{
    float4 position : SV_POSITION;
    float3 world : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float4 color : TEXCOORD2;
    float2 uv : TEXCOORD3;
};

float4 Cast(Vertex v) : SV_POSITION
{
    return mul(float4(v.position,1),Solar);
}

Projected Transform(Vertex v)
{
    Projected p;
    float3 pos=v.position;
    if (v.color.a>1.5)
    {
        // Preserve a two-pixel highlight radius at the far baseline.
        float size=max(1,length(Eye.xyz-Ball.xyz)*.00158/.0335);
        pos=Ball.xyz+(pos-Ball.xyz)*size;
    }
    p.position=mul(float4(pos,1),Camera);
    p.world=v.position;
    p.normal=v.normal;
    p.color=v.color;
    p.uv=v.uv;
    return p;
}

float shade(float3 position,float incidence)
{
    float3 q=mul(float4(position,1),Solar).xyz;
    float2 uv=q.xy*float2(.5,-.5)+.5;
    if (any(saturate(uv)!=uv)) return 1;
    float z=q.z-.00013-.00028*(1-incidence);
    float avg=0;
    [unroll] for (int i=-1;i<=1;++i)
    [unroll] for (int j=-1;j<=1;++j)
        avg+=Shadow.SampleCmpLevelZero(ShadowFilter,uv+float2(i,j)*.000315,z);
    return avg/9;
}

float footShadow(float2 delta)
{
    return 1-.45*exp(-dot(delta,delta)*8);
}

float4 Illuminate(Projected v) : SV_TARGET
{
    float3 n=normalize(v.normal);
    float3 p=v.world;
    float3 view=normalize(Eye.xyz-p);
    float3 light=normalize(float3(-.5,1.3,-.79));
    float ndl=saturate(dot(n,light));
    float sun=shade(p,ndl);
    float3 albedo=v.color.rgb;
    float tag=v.color.a;
    float roughness=.82;
    float occlusion=1;
    if (tag<-.5)
    {
        bool outer=tag < -1.5;
        if (Mode.x>.5) albedo=outer ? float3(.40,.092,.035) : float3(.66,.17,.056);
        if (Mode.x>1.5)
        {
            albedo=outer ? float3(.051,.195,.064) : float3(.12,.35,.105);
            albedo*=.94+.06*smoothstep(-.05,.05,sin(p.z*2.112));
        }
        float court=Grit.Sample(Cloth,p.xz*.77).r;
        float grain=Grit.Sample(Cloth,p.xz*.067).r;
        albedo*=(.63*court+.37*grain)*1.2;
        occlusion*=footShadow(p.xz-NearFoot.xz)*footShadow(p.xz-FarFoot.xz);
        float2 delta=p.xz-Ball.xz;
        occlusion*=1-.46*exp(-dot(delta,delta)*120/(.45+Ball.y))/(1+Ball.y);
        occlusion*=.8+.2*smoothstep(0,.5,abs(p.z));
        occlusion*=.63+.37*smoothstep(0,1.2,min(11.85-abs(p.x),18.85-abs(p.z)));
    }
    else if (tag>1.5)
    {
        albedo=Felt.Sample(Cloth,v.uv).rgb;
    }
    else if (tag>.5)
    {
        albedo=Skin.Sample(Cloth,v.uv).rgb*v.color.rgb;
        roughness=.57;
        occlusion=.91;
    }
    else if (p.y>2.2 && (abs(p.x)>11 || abs(p.z)>18))
    {
        occlusion=.58+.24*saturate(n.y);
    }
    float3 sky=lerp(float3(.19,.20,.235),float3(.41,.51,.66),saturate(n.y*.63+.39));
    float3 key=float3(1.23,1.08,.89)*ndl*sun;
    float3 halfVec=normalize(view+light);
    float shine=pow(saturate(dot(n,halfVec)),lerp(78,12,roughness))*.045*sun*ndl;
    float3 radiance=albedo*(key+sky)*occlusion+shine;
    if (tag>1.5) radiance+=albedo*.95;
    // Integrate the strand coverage over the projected pixel footprint.
    float3 atNet=Eye.xyz+(p-Eye.xyz)*(-Eye.z/max(.0001,p.z-Eye.z));
    float tape=.914+.155*atNet.x*atNet.x/40.83;
    float2 grid=float2(atNet.x*20,atNet.y*19/tape);
    float2 width=max(fwidth(grid),.01);
    float2 thread=1-smoothstep(.034-width*.5,.034+width*.5,abs(frac(grid+.5)-.5));
    thread=lerp(thread,.068,saturate((width-.28)*2));
    if (p.z>0 && abs(atNet.x)<6.38 && atNet.y>.025 && atNet.y<tape)
        radiance=lerp(radiance,float3(.012,.025,.041),saturate(thread.x+thread.y)*.78);
    float haze=saturate(length(Eye.xyz-p)*.00165);
    radiance=lerp(radiance,float3(.36,.48,.67),haze*haze*3);
    radiance=radiance*(1+.16*radiance)/(1+.57*radiance);
    float2 vignette=v.position.xy/Mode.yz-.5;
    radiance*=1.03-dot(vignette,vignette)*.35;
    return float4(pow(saturate(radiance),1/2.2),1);
}

"""Build the playable surface materials from the local court workshop."""
from pathlib import Path
import unreal as ue

src=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))/'CourtWorkshop'
assets=ue.EditorAssetLibrary
tools=ue.AssetToolsHelpers.get_asset_tools()
edit=ue.MaterialEditingLibrary
prop=ue.MaterialProperty
sample=ue.MaterialExpressionTextureSample
sampler=ue.MaterialSamplerType
dst='/Game/Harbour'

def load(name,normal=False,mask=False):
    refresh='-RefreshTextures' in cmd or ('-RefreshClay' in cmd and name=='Terre')
    if assets.does_asset_exist(dst+'/'+name) and not refresh:
        return assets.load_asset(dst+'/'+name)
    job=ue.AssetImportTask()
    for key,value in dict(filename=str(src/(name+'.png')),destination_path=dst,
                          destination_name=name,save=True,automated=True,replace_existing=True).items():
        job.set_editor_property(key,value)
    tools.import_asset_tasks([job])
    tex=assets.load_asset(dst+'/'+name)
    if not tex: raise RuntimeError('Missing '+name)
    comp=ue.TextureCompressionSettings
    tex.set_editor_property('virtual_texture_streaming',False)
    tex.set_editor_property('compression_settings',comp.TC_NORMALMAP if normal else comp.TC_MASKS if mask else comp.TC_DEFAULT)
    tex.set_editor_property('srgb',not (normal or mask))
    tex.set_editor_property('never_stream',True)
    tex.set_editor_property('max_texture_size',4096)
    assets.save_loaded_asset(tex,False)
    return tex

class Graph:
    def __init__(self,name):
        if assets.does_asset_exist(dst+'/'+name):
            self.mat=assets.load_asset(dst+'/'+name)
            edit.delete_all_material_expressions(self.mat)
        else:
            self.mat=tools.create_asset(name,dst,ue.Material,ue.MaterialFactoryNew())

    def node(self,cls,x,y,**fields):
        expr=edit.create_material_expression(self.mat,cls,x,y)
        for key,value in fields.items():
            expr.set_editor_property(key,value)
        return expr

    def attach(self,node,port,pin=''):
        if not edit.connect_material_property(node,pin,port):
            raise RuntimeError('Cannot attach '+str(port))

    def link(self,node,dst,pin,output=''):
        if not edit.connect_material_expressions(node,output,dst,pin):
            raise RuntimeError('Cannot link '+pin)

    def save(self):
        if not assets.save_loaded_asset(self.mat,False):
            raise RuntimeError('Cannot save '+self.mat.get_name())
        ue.log('BP_COURT_MATERIAL '+self.mat.get_name())

def surface(label,name,normal,rough,spec,tile):
    graph=Graph('M_'+label)
    parameter=ue.MaterialExpressionTextureSampleParameter2D
    tex=graph.node(parameter,-670,-155,parameter_name='PlayingField',texture=load(name),sampler_type=sampler.SAMPLERTYPE_COLOR)
    # Integrate each strip across the screen footprint so the far service
    # line remains continuous even at 720p and shallow viewing angles.
    uv0=graph.node(ue.MaterialExpressionTextureCoordinate,-1390,10)
    data=ue.CustomInput()
    data.set_editor_property('input_name','CourtUV')
    coverage=graph.node(ue.MaterialExpressionCustom,-1030,0,description="Regulation line coverage",
                        inputs=[data],output_type=ue.CustomMaterialOutputType.CMOT_FLOAT1,code="""
float2 p=(CourtUV-.5)*float2(23.9,37.8);
float2 w=max(fwidth(p),float2(.0001,.0001));
float2 a=abs(p);
float4 delta=a.xxyy-float4(5.46,4.09,11.835,6.375);
float4 pad=float4(.025,.025,.05,.025);
float4 fw=w.xxyy;
float4 strips=saturate((delta+pad)/fw+.5)-saturate((delta-pad)/fw+.5);
float4 reach=float4(11.885,11.885,5.485,4.115);
strips*=saturate((reach-a.yyxx)/w.yyxx+.5);
float centre=saturate((a.x+.025)/w.x+.5)-saturate((a.x-.025)/w.x+.5);
float marks=max(saturate((6.4-a.y)/w.y+.5),saturate((.05-abs(a.y-11.735))/w.y+.5));
float lines=max(max(strips.x,strips.y),max(strips.z,strips.w));
return pow(saturate(max(lines,centre*marks)),.76);
""")
    graph.link(uv0,coverage,'CourtUV')
    paint=graph.node(ue.MaterialExpressionConstant3Vector,-835,-380,constant=ue.LinearColor(.86,.886,.847,1))
    mixed=graph.node(ue.MaterialExpressionLinearInterpolate,-385,-170)
    graph.link(tex,mixed,'A')
    graph.link(paint,mixed,'B')
    # Let the clay show through the line paint. Keep analytic coverage
    # for subpixel lines at the far end.
    visibility=graph.node(ue.MaterialExpressionScalarParameter,-965,-275,parameter_name='LineClarity',default_value=1.)
    ink=graph.node(ue.MaterialExpressionMultiply,-633,-35)
    graph.link(coverage,ink,'A')
    graph.link(visibility,ink,'B')
    graph.link(ink,mixed,'Alpha')
    graph.attach(mixed,prop.MP_BASE_COLOR)
    glow=graph.node(ue.MaterialExpressionMultiply,-380,-420,const_b=.12)
    graph.link(ink,glow,'A')
    graph.attach(glow,prop.MP_EMISSIVE_COLOR)
    graph.attach(graph.node(ue.MaterialExpressionScalarParameter,-375,95,parameter_name='Roughness',default_value=rough),prop.MP_ROUGHNESS)
    graph.attach(graph.node(ue.MaterialExpressionScalarParameter,-375,195,parameter_name='Reflection',default_value=spec),prop.MP_SPECULAR)
    uv=graph.node(ue.MaterialExpressionTextureCoordinate,-930,335,u_tiling=23.9/tile,v_tiling=37.8/tile)
    detail=graph.node(parameter,-610,335,parameter_name='Grain',texture=load(normal,normal=True),sampler_type=sampler.SAMPLERTYPE_NORMAL)
    repeat=graph.node(ue.MaterialExpressionScalarParameter,-1050,650,parameter_name='Scale',default_value=1.)
    scaled=graph.node(ue.MaterialExpressionMultiply,-813,418)
    graph.link(uv,scaled,'A')
    graph.link(repeat,scaled,'B')
    graph.link(scaled,detail,'UVs')
    graph.attach(detail,prop.MP_NORMAL)
    graph.save()

def net():
    graph=Graph('M_Weave')
    graph.mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
    graph.mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
    graph.mat.set_editor_property('two_sided',True)
    thread=graph.node(sample,-690,180,texture=load('NetThread',mask=True),sampler_type=sampler.SAMPLERTYPE_MASKS)
    thread.set_editor_property('mip_value_mode',ue.TextureMipValueMode.TMVM_MIP_BIAS)
    bias=graph.node(ue.MaterialExpressionConstant,-980,300,r=-.92)
    graph.link(bias,thread,'MipBias')
    coverage=graph.node(ue.MaterialExpressionMultiply,-330,161)
    weave=graph.node(ue.MaterialExpressionScalarParameter,-706,433,parameter_name='ThreadCoverage',default_value=1.)
    graph.link(thread,coverage,'A','R')
    graph.link(weave,coverage,'B')
    graph.attach(coverage,prop.MP_OPACITY)
    tint=graph.node(ue.MaterialExpressionVectorParameter,-570,-145,parameter_name='Color',
                    default_value=ue.LinearColor(.003,.005,.009,1))
    graph.attach(tint,prop.MP_EMISSIVE_COLOR)
    graph.save()

def tape():
    mat=Graph('M_Lines')
    col=mat.node(ue.MaterialExpressionVectorParameter,-760,-160,parameter_name='Color',
                 default_value=ue.LinearColor(.8,.83,.79,1))
    mat.attach(col,prop.MP_BASE_COLOR)
    glow=mat.node(ue.MaterialExpressionMultiply,-330,110,const_b=.19)
    mat.link(col,glow,'A')
    mat.attach(glow,prop.MP_EMISSIVE_COLOR)
    mat.attach(mat.node(ue.MaterialExpressionConstant,-350,310,r=.91),prop.MP_ROUGHNESS)
    mat.save()

def contact():
    graph=Graph('M_Contact')
    graph.mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
    graph.mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
    graph.mat.set_editor_property('two_sided',True)
    v=graph.node(ue.MaterialExpressionVertexColor,-660,175)
    ink=graph.node(ue.MaterialExpressionConstant3Vector,-590,-110,constant=ue.LinearColor(.001,.002,.005,1))
    graph.attach(ink,prop.MP_EMISSIVE_COLOR)
    graph.attach(v,prop.MP_OPACITY,'A')
    graph.save()


def soil():
    # Per-vertex opacity on small airborne fragments and tapered skid prints.
    graph=Graph('M_Topsoil')
    graph.mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
    graph.mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
    graph.mat.set_editor_property('two_sided',True)
    pigment=graph.node(ue.MaterialExpressionVertexColor,-400,-165)
    graph.attach(pigment,prop.MP_EMISSIVE_COLOR)
    graph.attach(pigment,prop.MP_OPACITY,'A')
    graph.save()


def architecture():
    graph=Graph('M_Masonry')
    graph.mat.set_editor_property('two_sided',True)
    # Gamma-encoded paint colours retain precision on dark timber and brick.
    color=graph.node(ue.MaterialExpressionVertexColor,-820,-90)
    pigment=graph.node(ue.MaterialExpressionMultiply,-584,-90)
    graph.link(color,pigment,'A')
    graph.link(color,pigment,'B')
    graph.attach(pigment,prop.MP_BASE_COLOR)
    light=graph.node(ue.MaterialExpressionMultiply,-316,83,const_b=.089)
    graph.link(pigment,light,'A')
    graph.attach(light,prop.MP_EMISSIVE_COLOR)
    graph.attach(graph.node(ue.MaterialExpressionConstant,-392,294,r=.696),prop.MP_ROUGHNESS)
    graph.attach(graph.node(ue.MaterialExpressionConstant,-392,452,r=.238),prop.MP_SPECULAR)
    graph.save()


def supporters():
    graph=Graph('M_Grandstand')
    edit.set_base_material_usage(graph.mat,ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    v=graph.node(ue.MaterialExpressionVertexColor,-1200,-320)
    # Per-instance variation keeps adjacent seats from moving together.
    phase=graph.node(ue.MaterialExpressionPerInstanceRandom,-1250,310)
    def op(cls,x,y,a,b=None,pin='',**values):
        t=graph.node(cls,x,y,**values)
        graph.link(a,t,'A',pin)
        if b: graph.link(b,t,'B')
        return t
    mul=ue.MaterialExpressionMultiply
    add=ue.MaterialExpressionAdd
    # The same mesh works whether a spectator faces the baseline or the
    # sideline. UV0/1 carry the change from rest to applause, UV2 a local
    # head pivot for tracking the rally. Instance attributes store facing.
    def uniform(name,y):
        return graph.node(ue.MaterialExpressionScalarParameter,-1700,y,parameter_name=name,default_value=0.)
    parameters = dict(
        Phase=phase,
        MatchTime=uniform('StandsTime',735),
        Cheer=uniform('Applause',931),
        Tension=uniform('Attention',1028),
        TrackX=uniform('TrackLength',1129),
        TrackY=uniform('TrackWidth',1327),
        DeltaXY=graph.node(ue.MaterialExpressionTextureCoordinate,-1600,1614,coordinate_index=0),
        DeltaZ=graph.node(ue.MaterialExpressionTextureCoordinate,-1600,1763,coordinate_index=1),
        HeadOffset=graph.node(ue.MaterialExpressionTextureCoordinate,-1600,1922,coordinate_index=2),
        DirX=graph.node(ue.MaterialExpressionPerInstanceCustomData,-1600,2114,data_index=0),
        DirY=graph.node(ue.MaterialExpressionPerInstanceCustomData,-1600,2313,data_index=1))
    # VertexColor's RGB pin excludes alpha. Link its separate alpha directly.
    parameters['Lift']=v
    ports=[]
    for name in parameters:
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',name)
        ports.append(pin)
    move=graph.node(ue.MaterialExpressionCustom,-559,682,inputs=ports,
        description='Track ball, lean in and applaud the point',
        output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3,code="""
float2 fw=float2(DirX,DirY);
float2 side=float2(-DirY,DirX);
float t=MatchTime+Phase*8.9;
float look=dot(side,float2(TrackX,TrackY));
float bow=dot(fw,float2(TrackX,TrackY));
float active=smoothstep(.03+.17*Phase,.85,Cheer)*(1.-smoothstep(.92,1.,Phase));
float clap=abs(sin(t*(8.6+3.8*Phase)));
// The upper rows follow a beat later. Nobody claps on a live ball.
float lean=smoothstep(.054+.31*Phase,.86+.12*Phase,Tension);
float sway=sin(t*(1.3+Phase*.62))*(1.-.51*lean);
float pitch=0.82*sin(t*(2.03+.87*Phase));
float eyes=look*(.56+.17*Phase)+sway*.083;
float2 gaze=float2(-HeadOffset.y, HeadOffset.x)*sin(eyes)+HeadOffset*(cos(eyes)-1.);
float2 shift=DeltaXY+float2(-1.55*abs(DeltaZ.y)*clap,DeltaZ.y*(6.32*clap));
shift*=active;
shift+=gaze+float2(pitch*1.9-bow*2.81+lean*(6.5+2.4*Phase),sway*2.38+look*3.)*Lift;
float dz=active*(DeltaZ.x+Lift*(4.3+1.89*clap+4.*Phase)+1.21*abs(DeltaZ.y)*pitch);
return float3(shift.x*fw+shift.y*side,Lift*(pitch*1.6-1.63*lean)+dz);
""")
    for name,node in parameters.items():
        graph.link(node,move,name,'A' if name=='Lift' else '')
    graph.attach(move,prop.MP_WORLD_POSITION_OFFSET)
    # UV3 carries fitted skin coordinates or the front of the garment.
    # The neutral texture is only a default, the active face map is assigned
    # by the local cast at runtime and never embedded in this material.
    uv=graph.node(ue.MaterialExpressionTextureCoordinate,-1850,-640,coordinate_index=3)
    photo=graph.node(ue.MaterialExpressionTextureSampleParameter2D,-1490,-1110,parameter_name='Complexion',
                     texture=load('Terre'),sampler_type=sampler.SAMPLERTYPE_COLOR)
    graph.link(uv,photo,'UVs')
    ports=[]
    inputs={'Pigment':v,'Palette':phase,'SurfaceUV':uv,'Portrait':photo,'Summer':uniform('Summer',-1210)}
    for label in inputs:
        pin=ue.CustomInput()
        pin.set_editor_property('input_name',label)
        ports.append(pin)
    cloth=graph.node(ue.MaterialExpressionCustom,-630,-583,inputs=ports,
        description='Spectator complexion and fabric',output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3,code="""
float3 rgb=Pigment.rgb;
float2 st=SurfaceUV;
float3 phaseColour=frac(Palette*float3(14.2,37.7,231.1));
float luminance=.754+.51*phaseColour.g;
// Analytic coverage softens the distant eye socket instead of flickering.
float px=max(.0016,max(fwidth(st.x),fwidth(st.y)));
if (st.x<-.94)
{
    // Negative U lanes use the same wrapped UV layout for high and low
    // resolution portraits and a small cheek patch for the forearms.
    float2 q=float2(frac(st.x),st.y);
    float3 tone=Portrait.rgb;
    if (st.x>-3.02)
    {
        float x=abs(q.x-.5);
        float curve=sin(17.5*x-.73);
        float scale=min(.037,px*.85);
        float eyebrow=length(float2((x-.115)/.063,(q.y-.321+.013*curve)/.011));
        float brow=(1.-smoothstep(.48,1.12+67.*scale,eyebrow))*(1.-smoothstep(.007,.046,px));
        tone*=1.-(.62+.19*phaseColour.r)*brow;
        float2 lid=float2((x-.119)/.042,(q.y-.366)/.014);
        float socket=1.-smoothstep(.61,1.56+scale*57.,length(lid));
        tone*=1.-.325*socket;
        if (st.x<-2.01)
        {
            // The lower tier uses closed topology. Add a soft pupil at
            // distance, matching the separate eyes on the detailed model.
            float pupil=length(lid*float2(1.88,.92));
            tone*=1.-.68*(1.-smoothstep(.31,.92+scale*43.,pupil));
        }
        float chin=smoothstep(.58,.689,q.y+.44*x)*smoothstep(.062,.137,x+abs(q.y-.592));
        tone*=1.-chin*.26*smoothstep(.58,.88,phaseColour.b);
    }
    rgb*=tone*float3(1.08,1.022,.984);
}
else if (st.x>.09 && st.x<.91)
{
    float u=abs(st.x-.5);
    float v=st.y;
    float2 eye=float2((u-.114)/.043,(v-.373)/.0125);
    float w=clamp(px*18.,.18,1.53);
    float rim=1.-smoothstep(.64-w*.4,.98+w*.69,length(eye));
    float iris=1.-smoothstep(.75-w*.28,1.+w,length(eye*float2(2.17,.81)));
    float crease=length(float2((u-.114)/.06,(v-.35+.009*sin(u*19.))/.010));
    float brow=1.-smoothstep(.45,1.+1.77*w,crease);
    float3 tint=clamp(Portrait.rgb/float3(.34,.177,.123),.36,1.8);
    float3 skin=rgb*lerp(1.,tint,.89);
    float3 white=lerp(skin,float3(.167,.148,.131),.45)*(.6+.14*phaseColour.r);
    float3 pupil=float3(.013,.010,.009)*(.69+.55*phaseColour.r);
    float3 globe=lerp(white,pupil,iris);
    globe=lerp(globe,skin*.218,smoothstep(.18,.84,w));
    float creaseLine=length(float2(eye.x*.87,eye.y+.62));
    skin*=1.-.36*(1.-smoothstep(.64,1.81+w,creaseLine));
    skin=lerp(skin,globe,rim*.89);
    skin*=1.-brow*.82;
    float lips=length(float2((u/.087),(v-.578)/.0074));
    skin*=1.-.64*(1.-smoothstep(.5,1.+w*2.,lips));
    float mask=smoothstep(.55,.627,v+u*.39)*smoothstep(.077,.156,u+abs(v-.589));
    skin*=1.-mask*(.09+.57*smoothstep(.63,.85,phaseColour.b));
    // Facial features stop just before the ears.
    rgb=lerp(rgb,skin,1.-smoothstep(.209,.292,u));
}
if (st.x>1.23)
{
    float v=st.y;
    float u=abs(frac(st.x+.5)-.5);
    float fold=sin(43.*v+18.*u+2.43*sin(23.*u+Palette*6.));
    float rib=sin(109.*v+8.*u+fold);
    rgb*=1.+(.035*fold+.022*rib)*(1.-smoothstep(.027,.11,px));
    if (st.x<3.)
    {
        float seam=smoothstep(.026,.08,u);
        float lines=abs(frac(v*6.6+u*.66)-.5);
        float stripe=1.-smoothstep(.108,.154+min(.19,px),lines);
        float vest=smoothstep(.055,.102,u+.16*(.64-v));
        float3 other=lerp(float3(.022,.031,.043),float3(.64,.62,.55),step(.43,phaseColour.g));
        float style=frac(Palette*9.1);
        if (style<.149) rgb=lerp(rgb,other,.58*stripe*(1.-smoothstep(.02,.11,px)));
        else if (style<.27) rgb=lerp(rgb,other,.46*vest);
        else if (style<.41) rgb*=.71+.29*seam;
        else if (style<.54) rgb=lerp(rgb,other,.69*(1.-smoothstep(.012,.021,abs(v-.735))));
        float3 dye=.644+.68*phaseColour;
        rgb*=dye;
        // Leave the strong kit colours to the two players. Summer seats
        // carry navy, pale cotton and a few muted colour accents.
        float lightness=dot(rgb,float3(.2126,.7152,.0722));
        float3 muted=lerp(rgb,lightness*float3(.96,.98,1.),.68);
        float3 linen=float3(.91,.897,.855)*(.59+.39*phaseColour.r);
        float3 navy=float3(.016,.023,.033)*(.68+.74*phaseColour.r);
        float3 fabric=lerp(muted,linen,smoothstep(.56,.87,phaseColour.b));
        fabric=lerp(fabric,navy,1.-smoothstep(.12,.36,phaseColour.b));
        rgb=lerp(rgb,fabric,Summer);
    }
    rgb*=.56+.44*smoothstep(.17,.68,v);
}
return saturate(rgb*luminance);
""")
    for name,source in inputs.items():
        graph.link(source,cloth,name)
    graph.attach(cloth,prop.MP_BASE_COLOR)
    graph.attach(op(mul,-333,-50,cloth,const_b=.072),prop.MP_EMISSIVE_COLOR)
    graph.attach(graph.node(ue.MaterialExpressionConstant,-270,160,r=.735),prop.MP_ROUGHNESS)
    graph.save()

cmd=ue.SystemLibrary.get_command_line()
clay_only='-RefreshClay' in cmd
if not clay_only:
    if '-StandOnly' not in cmd:
        contact()
        soil()
        architecture()
    supporters()
if '-OnlyThreads' not in cmd and '-StandOnly' not in cmd:
    surface('Hard','CentreCourt','CourtPebble',.68,.24,1.33)
    load('Terre')
    load('Garden')
    load('ClayGrain',normal=True)
    load('GrassBlade',normal=True)
if '-StandOnly' not in cmd:
    if not clay_only:
        tape()
    net()

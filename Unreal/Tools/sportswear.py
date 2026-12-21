"""Build the courtside fabric and felt materials from the game's own art."""
from pathlib import Path
from runpy import run_path
import unreal as ue

base='/Game/Harbour'
assets=ue.EditorAssetLibrary
edit=ue.MaterialEditingLibrary
tools=ue.AssetToolsHelpers.get_asset_tools()
port=ue.MaterialProperty
C=ue.MaterialExpressionConstant


class Material:
    def __init__(self,name,two_sided):
        self.name=name
        path=base+'/'+name
        if assets.does_asset_exist(path):
            self.mat=assets.load_asset(path)
            edit.delete_all_material_expressions(self.mat)
        else:
            self.mat=tools.create_asset(name,base,ue.Material,ue.MaterialFactoryNew())
        self.mat.set_editor_property('two_sided', two_sided)

    def node(self,cls,x,y,**kwargs):
        expr=edit.create_material_expression(self.mat,cls,x,y)
        for name,value in kwargs.items():
            expr.set_editor_property(name,value)
        return expr

    def connect(self,expr,prop):
        if not edit.connect_material_property(expr,'',prop):
            raise RuntimeError('Missing material property '+str(prop))

    def custom(self,description,inputs,code,kind=ue.CustomMaterialOutputType.CMOT_FLOAT3,x=-540,y=-220):
        ports=[]
        for key in inputs:
            pin=ue.CustomInput()
            pin.set_editor_property('input_name',key)
            ports.append(pin)
        out=self.node(ue.MaterialExpressionCustom,x,y,description=description,
                      inputs=ports,output_type=kind,code=code)
        for key,expr in inputs.items():
            if not edit.connect_material_expressions(expr,'',out,key):
                raise RuntimeError('Unlinked '+description+' input '+key)
        return out

    def swatch(self,name,tint,x,y):
        return self.node(ue.MaterialExpressionVectorParameter,x,y,
                         parameter_name=name,default_value=ue.LinearColor(*tint,1))

    def finish(self,roughness,spec):
        finish=self.node(C,-381,306,r=roughness) if isinstance(roughness,(float,int)) else roughness
        self.connect(finish,port.MP_ROUGHNESS)
        self.connect(self.node(C,-375,427,r=spec),port.MP_SPECULAR)
        if not assets.save_loaded_asset(self.mat,False):
            raise RuntimeError('Cannot save '+self.name)
        ue.log('BP_EQUIPMENT '+self.name)


def weave_normal(m,uv,field,shaders):
    """Reconstruct the cloth normal from the height in centimetres."""
    m.mat.set_editor_property('tangent_space_normal',False)
    vertex_normal=m.node(ue.MaterialExpressionVertexNormalWS,-1985,1510)
    smooth=m.node(ue.MaterialExpressionVertexInterpolator,-1475,1502)
    if not edit.connect_material_expressions(vertex_normal,'',smooth,''):
        raise RuntimeError('Cannot interpolate the fitted fabric normals')
    position=m.node(ue.MaterialExpressionWorldPosition,-1235,1783)
    normal=m.custom('Knit surface gradient in world space',
                    dict(Coord=uv,NormalWS=smooth,Position=position,Field=field),
                    (shaders/'KnitNormal.hlsl').read_text(encoding='utf-8'),x=-603,y=1137)
    m.connect(normal,port.MP_NORMAL)


def make_court_wear():
    """The cuff and trainers share one draw call on each close-up model."""
    m=Material('M_CourtWear',True)
    shaders=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / 'Tools' / 'AthleteShaders'
    uv=m.node(ue.MaterialExpressionTextureCoordinate,-1640,-380)
    ring=m.node(ue.MaterialExpressionTextureCoordinate,-1670,511,coordinate_index=3)
    tint=m.node(ue.MaterialExpressionVertexColor,-1650,-142)
    base_color=m.swatch('Color',(1,1,1),-1650,93)
    pique=m.node(ue.MaterialExpressionTextureSample,-1620,-735,texture=assets.load_asset(base+'/Pique'))
    sweat=m.node(ue.MaterialExpressionScalarParameter,-1660,796,parameter_name='Moisture',default_value=0.)
    field=m.custom('Terry loops and binding',dict(Coord=uv,Spoke=ring,Moisture=sweat),
                   (shaders/'Terry.hlsl').read_text(encoding='utf-8'),x=-1160,y=615)
    weave_normal(m,uv,field,shaders)
    cloth=m.custom('Cotton and pique',dict(Tint=tint,Dye=base_color,Stitch=pique,Field=field),
                   'return Tint.rgb*Dye.rgb*lerp(.843+.274*Stitch.rgb,Field.yyy,Field.z);')
    m.connect(cloth,port.MP_BASE_COLOR)
    m.finish(.787,.186)


def make_court_grip():
    """Shaped overgrip, with the palm shadow on the tape and a clean end badge."""
    m=Material('M_CourtGrip',False)
    shaders=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / 'Tools' / 'AthleteShaders'
    uv=m.node(ue.MaterialExpressionTextureCoordinate,-1640,-380)
    ring=m.node(ue.MaterialExpressionTextureCoordinate,-1670,511,coordinate_index=3)
    tint=m.node(ue.MaterialExpressionVertexColor,-1650,-142)
    base_color=m.swatch('Color',(1,1,1),-1650,93)
    sweat=m.node(ue.MaterialExpressionScalarParameter,-1660,796,parameter_name='Moisture',default_value=0.)
    field=m.custom('Spiral overgrip',dict(Coord=uv,Spoke=ring,Pigment=tint,Moisture=sweat),
                   (shaders/'GripField.hlsl').read_text(encoding='utf-8'),x=-1160,y=615)
    weave_normal(m,uv,field,shaders)
    tape=m.custom('Worn tape and contact',dict(Tint=tint,Dye=base_color,Field=field),
                  'return Tint.rgb*Dye.rgb*Field.y*(1.-Field.z*float3(.012,.072,.126));')
    m.connect(tape,port.MP_BASE_COLOR)
    rough=m.custom('Worn edge',dict(Field=field,Coord=uv),
                   'return lerp(.392,.741-.232*Field.z,Coord.x);',
                   ue.CustomMaterialOutputType.CMOT_FLOAT1,x=-468,y=308)
    m.finish(rough,.346)


def shirt_relief(m,uv,vertex,cloth):
    """Reconstruct woven detail from the same moving folds as the shirt mesh."""
    shaders=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / 'Tools' / 'AthleteShaders'
    strain=m.node(ue.MaterialExpressionTextureCoordinate,-1830,895,coordinate_index=3)
    wet=m.node(ue.MaterialExpressionComponentMask,-1665,1110,r=True,g=False,b=False,a=False)
    if not edit.connect_material_expressions(vertex,'A',wet,'Input'):
        raise RuntimeError('Cannot read jersey moisture')
    field=m.custom('Seams and tension in the cut cloth',dict(Coord=uv,Strain=strain,Moisture=wet),
                   (shaders/'KnitField.hlsl').read_text(encoding='utf-8'),x=-1235,y=831)
    weave_normal(m,uv,field,shaders)
    facing=m.node(ue.MaterialExpressionTwoSidedSign,-886,-849)
    return m.custom('Occlusion under stitching and folded cuffs',
                    dict(ColorIn=cloth,Field=field,Coord=uv,Facing=facing),
                    'float inner=step(12.,Coord.x)*saturate(-Facing);'
                    'return ColorIn*Field.y*(1.-.80*inner);',x=-275,y=-328)


def make_kit(close=False):
    m=Material('M_CourtKit' if close else 'M_ProKit',True)
    uv=m.node(ue.MaterialExpressionTextureCoordinate,-1564,-380)
    v=m.node(ue.MaterialExpressionVertexColor,-1564,-200)
    dye=m.swatch('Color',(1,1,1),-1564,90)
    thread=m.swatch('Thread',(.88,.91,.94),-1564,284)
    pattern=m.node(ue.MaterialExpressionScalarParameter,-1564,497,
                   parameter_name='Pattern',default_value=-1.)
    weave=m.node(ue.MaterialExpressionTextureSample,-1564,-735,texture=assets.load_asset(base+'/Pique'))
    # UV ranges denote body, shorts and sleeve panels. fwidth averages out
    # the fine pin mesh when the camera moves to the other end of the court.
    cloth=m.custom('Double knit with bound seams and chest embroidery',
                   dict(U=uv,Tint=v,Dye=dye,Thread=thread,Cut=pattern,Stitch=weave),"""
float3 ink=Tint.rgb*Dye.rgb;
float2 texel=fwidth(U);
float dt=max(max(texel.x,texel.y),.0001);
float crisp=1.-smoothstep(.044,.11,dt);
float3 jersey=ink*(.843+.274*Stitch.rgb);
if(Cut<-.5) return jersey;
bool top=U.x<6.01;
bool shorts=U.x>=8. && U.x<11.1;
bool sleeve=U.x>=12. && U.x<14.1;
float width=max(.002,max(texel.x,texel.y)*.65);
float u=top ? U.x/6. : shorts ? (U.x-8.)/3. : (U.x-12.)*.5;
float wave=U.y+.188*sin(u*6.283185)-.043*cos(18.84956*u);
float soft=1.-smoothstep(.006,.066,dt);
float micro=(.5+.5*cos(222.1*U.x))*(.5+.5*cos(297.5*U.y+sin(222.1*U.x)));
float breathe=.42+.58*smoothstep(.28,.48,abs(frac(u)-.5));
jersey*=1.-.15*micro*soft*breathe;
if(top)
{
    // Panel variation follows a diagonally cut yoke.
    float stripeDistance=sin(18.8*wave+2.1*cos(u*12.56)+Cut)*.5+.5;
    float yoke=smoothstep(1.65,2.29,wave);
    float mesh=sin(393.*U.x+57.*wave);
    float panel=.5+.5*sin((5.+fmod(Cut,4.))*wave+Cut*.8);
    jersey*=1.+(.065*stripeDistance+.11*panel-.06)*yoke+.032*mesh*soft;
    float aa=max(texel.y,.004);
    float seam=1.-smoothstep(.004,.004+aa,abs(U.y-.084));
    jersey*=1.-(.31*seam*crisp);
    // Flatlock seams. Length is measured across the pattern piece, so
    // the stitches keep their phase when the sleeve or chest stretches.
    float side=abs(frac(U.x/3.)*3.-1.5);
    float delta=side-(.65+.085*cos(3.35*(U.y-1.7))-.163*smoothstep(1.84,2.77,U.y));
    float gap=abs(delta);
    float hem=abs(abs(U.y-.056)-.021);
    float binding=abs(U.y-3.33);
    float edgeGap=min(min(abs(gap-.017),hem),binding);
    float crown=min(gap,min(hem,binding));
    float ridges=(1.-smoothstep(.002,.005+width,edgeGap))*(.68+.32*sin(U.y*278.)*soft);
    float tuck=1.-smoothstep(.005,.016+width,crown);
    float sheen=1.-smoothstep(.002,.017+width,abs(delta+.029));
    float mask=1.-smoothstep(2.85,3.2,U.y);
    jersey*=1.+(ridges*.23-.25*tuck+.11*sheen*mask)*crisp;
    // Breathable mesh knitted directly into the side panels.
    float vent=smoothstep(-.01,.08,delta)*(1.-smoothstep(1.58,2.24,U.y));
    float2 knitCell=U*float2(35.,41.);
    knitCell.x+=fmod(floor(knitCell.y),2.)*.5;
    float hole=1.-smoothstep(.10,.29,length(frac(knitCell)-.5));
    jersey*=1.-vent*(.089+.36*hole*soft);
    // Tonal back chevrons stop short of the badge and shoulder seams.
    float back=step(3.,U.x)*smoothstep(.44,.75,U.y)*(1.-smoothstep(2.,2.33,U.y))*mask;
    float band=abs(frac((U.y+.51*side)*7.-Cut*.5)-.5);
    jersey*=1.-.087*back*(1.-smoothstep(.041,.042+width*7.,band))*crisp;
    // Small woven tab at the lower hem.
    float2 flag=abs((U-float2(1.009,.235))*float2(1.,1.5));
    float badge=1.-smoothstep(-width,width,max(flag.x-.091,flag.y-.087));
    float block=1.-smoothstep(-width,width,max(abs(flag.x+.006)-.052,flag.y-.031));
    jersey=lerp(jersey,.037+Thread.rgb*(.09+.69*block),crisp*badge);
    // Sport mark at the left chest, plus a small rear neck mark.
    float2 d=(U-float2(1.927,2.113))*float2(1.,.95);
    float2 n=(U-float2(4.5,2.435))*float2(1.5,1.35);
    d=abs(d.x)+abs(d.y)<abs(n.x)+abs(n.y)?d:n;
    float t=d.x-.45*d.y;
    float mark=max(min(min(abs(t-.082),abs(t+.082)),abs(t))-.022,abs(d.y)-.063);
    float alpha=(1.-smoothstep(-width,width,mark))*crisp;
    float3 logo=Thread.rgb*(.755+.45*Stitch.rgb+.105*cos(237.*d.x-109.*d.y)*soft);
    jersey=lerp(jersey,logo,alpha);
}
if(sleeve)
{
    float cuff=abs(abs(U.y-1.301)-.033);
    float rail=abs(abs(U.x-13.)-.5);
    float hem=1.-smoothstep(.002,.004+width,min(cuff,abs(rail-.013)));
    float thread=.68+.32*sin(U.x*265.)*soft;
    jersey*=1.+(.173*hem*thread-.22*(1.-smoothstep(.004,.015+width,rail)))*crisp;
    float rib=(.5+.5*sin(U.x*334.+U.y*4.));
    jersey*=1.-.16*rib*soft*smoothstep(1.262,1.32,U.y);
}
if(shorts)
{
    float cord=1.-smoothstep(.005,.005+width,abs(U.y-1.28));
    float piping=1.-smoothstep(.006,.006+width,abs(U.x-8.758));
    float pocket=abs(U.x-8.80-.18*smoothstep(.11,.63,U.y));
    float stitching=1.-smoothstep(.002,.006+width,abs(pocket-.013));
    float cut=(1.-smoothstep(.002,.018+width,pocket))-.61*stitching;
    jersey*=1.-.32*cut*crisp*(1.-smoothstep(.56,.615,U.y));
    jersey=lerp(jersey,Thread.rgb,(.29*cord+.52*piping)*crisp);
}
return jersey;
""")
    if close:
        cloth=shirt_relief(m,uv,v,cloth)
    m.connect(cloth,port.MP_BASE_COLOR)
    m.finish(.713 if close else .787,.204 if close else .186)


def make_ball():
    m=Material('M_LiveFelt',False)
    felt=m.node(ue.MaterialExpressionTextureSample,-1510,-470,texture=assets.load_asset(base+'/Felt'))
    uv=m.node(ue.MaterialExpressionTextureCoordinate,-1490,-126)
    rim=m.node(ue.MaterialExpressionFresnel,-1515,173,exponent=2.78,base_reflect_fraction=.001)
    ink=m.custom('Wool nap and recessed seam',dict(U=uv,Wool=felt,Edge=rim),"""
float pixel=max(fwidth(U.x),fwidth(U.y));
float close=1.-smoothstep(.003,.019,pixel);
float seam=smoothstep(.28,.76,Wool.b);
float2 q=frac(U+float2(.13,.04))-float2(.5,.5);
float stripeDistance=abs(length(q*float2(2,1))-.035);
float ring=(1.-smoothstep(.001,.0025+pixel,stripeDistance))*close;
float3 surface=Wool.rgb*float3(.955,1.,1.195);
float nap=1.-.094*seam;
surface*=nap*(1.-.52*ring);
surface=lerp(surface,float3(.79,1.,.012),.23*(1.-close));
float3 fuzz=lerp(float3(.138,.174,.052),float3(.18,.19,.135),seam);
return saturate(surface+Edge*fuzz);
""")
    m.connect(ink,port.MP_BASE_COLOR)
    emission=m.custom('Distant visibility',dict(ColorIn=ink,U=uv),"""
float far=smoothstep(.016,.062,max(fwidth(U.x),fwidth(U.y)));
return ColorIn.rgb*(.071+.52*far);
""",x=-240,y=68)
    m.connect(emission,port.MP_EMISSIVE_COLOR)
    compression=m.node(ue.MaterialExpressionScalarParameter,-1537,531,parameter_name='Compression',default_value=0.)
    normal=m.node(ue.MaterialExpressionVertexNormalWS,-1342,759)
    offset=m.custom('Impact in the court plane',dict(N=normal,Squash=compression),"""
// The quaternion rotates the seam. Compression stays normal to the court.
float h=max(0.,1.+N.z);
return float3(N.xy*.42*Squash,-min(h,Squash*(.92+.54*h)))*3.35;
""",x=-590,y=647)
    m.connect(offset,port.MP_WORLD_POSITION_OFFSET)
    m.finish(.927,.145)


def make_detail_ball():
    m=Material('M_CourtBall',True)
    uv=m.node(ue.MaterialExpressionTextureCoordinate,-1540,-370)
    tag=m.node(ue.MaterialExpressionVertexColor,-1490,-204)
    edge=m.node(ue.MaterialExpressionFresnel,-1530,77,exponent=2.15,base_reflect_fraction=.002)
    ink=m.custom('Optic felt, pile direction, rubber channel and tour stamp',
                 dict(P=uv,Tag=tag,Grazing=edge),"""
// The panels both carry a small printed three-stroke mark. Projection is
// in object space, so the pile and stamp rotate with the simulated spin.
float2 p=P.xy;
float2 grad=fwidth(p);
float aa=clamp(max(grad.x,grad.y),.0007,.047);
float detail=1.-smoothstep(.009,.029,aa);
float seam=smoothstep(.07,.94,Tag.r);
float tuft=Tag.b;
float2 cell=p*float2(234,199);
cell.x+=.34*sin(cell.y*1.74);
float2 g=floor(cell);
float3 h=frac(g.xyx*float3(.1031,.103,.0973));
h+=dot(h,h.yzx+33.33);
float r=frac((h.x+h.y)*h.z)-.5;
float2 q=p*float2(.68,.93)+.01;
float nap=sin(q.x*268.+sin(q.y*107.+.354*cos(q.x*114.)))*sin(q.y*92.+q.x*51.);
float grit=detail*(.44*r+.064*nap);
float3 optic=float3(.584,.867,.014)*(1.+grit);
float3 fiber=lerp(optic,float3(.706,.933,.135),.23*tuft);
float3 base=lerp(fiber,float3(.826,.857,.658)*(1.+.052*r),seam);
base*=.42+.61*Tag.g;

// Small rubber stamp. The number is built from line segments to keep
// the lettering sharp at any magnification.
float2 d=p+float2(.076,0.);
float v=d.x+.44*d.y;
float bars=max(min(min(abs(v-.089),abs(v+.089)),abs(v))-.026,abs(d.y)-.091);
float2 t=p-float2(.144,0.);
float top=abs(length(float2(t.x,min(0.,t.y+.023)))-.047)-.009;
top=max(top,t.y+.022);
float diag=max(abs(t.x+.94*t.y-.019)-.013,abs(t.y-.007)-.036);
float foot=max(abs(t.x)-.049,abs(t.y-.048)-.009);
float printDist=min(bars,min(min(top,diag),foot));
float stamp=1.-smoothstep(-aa*.6,aa*.6,printDist+.006*r);
base=lerp(base,float3(.012,.057,.014),stamp*saturate(.91+.17*r-.35*tuft));
float3 halo=lerp(float3(.21,.19,.056),float3(.124,.12,.112),seam);
return saturate(base+halo*Grazing*(1.+tuft*.45));
""")
    pressure=m.node(ue.MaterialExpressionScalarParameter,-1555,432,parameter_name='Compression',default_value=0.)
    world=m.node(ue.MaterialExpressionWorldPosition,-1405,638)
    centre=m.node(ue.MaterialExpressionObjectPositionWS,-1320,845)
    held=m.node(ue.MaterialExpressionScalarParameter,-1264,-705,parameter_name='InHand',default_value=0.)
    pads={f'Pad{i}': m.swatch(f'Pad{i}',(0.,0.,0.),-1580,-920-187*i) for i in range(12)}
    shaders=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / 'Tools' / 'AthleteShaders'
    shade=m.custom('Moving shadows from the tossing hand',
                   dict(Wool=ink,World=world,Centre=centre,Held=held,**pads),
                   (shaders/'PalmShade.hlsl').read_text(encoding='utf-8'),x=-282,y=-705)
    m.connect(shade,port.MP_BASE_COLOR)
    m.connect(m.custom('Felt scatter',dict(C=shade),'return .044*C;',x=-247,y=82),port.MP_EMISSIVE_COLOR)
    offset=m.custom('Court-normal impact',dict(World=world,Centre=centre,Squash=pressure),"""
float3 D=World-Centre;
float height=max(0.,D.z+3.35);
float fall=min(height,Squash*(3.082+.54*height));
return float3(D.xy*(.42*Squash),-fall);
""",x=-665,y=599)
    m.connect(offset,port.MP_WORLD_POSITION_OFFSET)
    m.finish(.948,.089)


def make_hardware():
    # A separate material keeps deformation enabled on the racquet
    # without a velocity pass on the stadium's static painted surfaces.
    m=Material('M_Carbon',False)
    color=m.swatch('Color',(1.,1.,1.),-830,36)
    lighting=m.node(ue.MaterialExpressionVertexColor,-830,217)
    coating=m.node(ue.MaterialExpressionMultiply,-397,72)
    rough=m.node(ue.MaterialExpressionLinearInterpolate,-397,275,const_a=.655,const_b=.392)
    # White on the frame, strings and fittings. The overgrip uses
    # vertex RGB for contact and a matte finish under the palm.
    for source,channel,target,pin in ((color,'',coating,'A'),(lighting,'',coating,'B'),
                                      (lighting,'A',rough,'Alpha')):
        if not edit.connect_material_expressions(source,channel,target,pin):
            raise RuntimeError('Missing overgrip input '+pin)
    m.connect(coating,port.MP_BASE_COLOR)
    m.finish(rough,.346)


# Both the court builder and the player workshop can replace the limb material.
# Re-attach its velocity inputs in either build order.
write_deformation = run_path(str(Path(ue.Paths.convert_relative_path_to_full(
    ue.Paths.project_dir())) / 'Tools' / 'mesh_velocity.py'))['write_deformation']


make_kit()
make_kit(close=True)
make_court_wear()
make_court_grip()
make_ball()
make_detail_ball()
make_hardware()
for material in ('/Game/Harbour/M_ProKit','/Game/Harbour/M_CourtKit','/Game/Harbour/M_CourtWear',
                 '/Game/Harbour/M_CourtGrip','/Game/Harbour/M_Carbon',
                 '/Game/Harbour/M_Knit','/Game/HarbourPlayers/M_Athlete'):
    write_deformation(material)

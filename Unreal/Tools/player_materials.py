"""Import the locally prepared player maps into Unreal. No external services."""
from pathlib import Path
import unreal as ue

folder = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / 'Players'
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary
dest = '/Game/HarbourPlayers'
if not assets.does_directory_exist(dest):
    assets.make_directory(dest)


def load_map(name, normal=False, mask=False):
    if '-KeepMaps' in ue.SystemLibrary.get_command_line() and assets.does_asset_exist(dest + '/' + name):
        return assets.load_asset(dest + '/' + name)
    path = folder / (name + '.png')
    if not path.exists():
        return None
    job = ue.AssetImportTask()
    for key, value in dict(filename=str(path), destination_path=dest, destination_name=name,
                           save=True, automated=True, replace_existing=True).items():
        job.set_editor_property(key, value)
    tools.import_asset_tasks([job])
    out = assets.load_asset(dest + '/' + name)
    if not out:
        raise RuntimeError('Could not import ' + name)
    compression = (ue.TextureCompressionSettings.TC_NORMALMAP if normal else
                   ue.TextureCompressionSettings.TC_MASKS if mask else
                   ue.TextureCompressionSettings.TC_DEFAULT)
    out.set_editor_property('compression_settings', compression)
    out.set_editor_property('srgb', not (normal or mask))
    out.set_editor_property('max_texture_size', 2048)
    assets.save_loaded_asset(out, False)
    return out


def make_material(name, skin, normal, cavity, roughness, donor=None, weight=0.):
    path = dest + '/' + name
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, dest, ue.Material, ue.MaterialFactoryNew())

    def node(cls, x, y, **attrs):
        expr = edit.create_material_expression(mat, cls, x, y)
        for k, v in attrs.items():
            expr.set_editor_property(k, v)
        return expr

    def assign(src, slot, channel=''):
        if not edit.connect_material_property(src, channel, slot):
            raise RuntimeError('Could not connect ' + str(slot))

    prop = ue.MaterialProperty
    sample = ue.MaterialExpressionTextureSample
    sampler = ue.MaterialSamplerType
    if donor:
        blend = node(ue.MaterialExpressionScalarParameter,-1350,-1045,
                     parameter_name='Blend', default_value=weight)
    def layer(source, suffix, kind, y):
        if not donor:
            return node(sample, -1560, y, texture=source, sampler_type=kind)
        extra = assets.load_asset(dest + '/' + donor + suffix)
        if not extra:
            raise RuntimeError('Missing second complexion map ' + suffix)
        # All athletes share one program. Changing a player only replaces
        # the six texture bindings and a few uniform values.
        parameter = ue.MaterialExpressionTextureSampleParameter2D
        tex = node(parameter,-1690,y,texture=source,sampler_type=kind,parameter_name='First'+suffix)
        counterpart = node(parameter,-1690,y+210,texture=extra,sampler_type=kind,parameter_name='Second'+suffix)
        mix = node(ue.MaterialExpressionLinearInterpolate, -980, y)
        edit.connect_material_expressions(tex, '', mix, 'A')
        edit.connect_material_expressions(counterpart, '', mix, 'B')
        edit.connect_material_expressions(blend, '', mix, 'Alpha')
        return mix

    base = layer(skin, '_Skin', sampler.SAMPLERTYPE_COLOR, -630)
    tint = node(ue.MaterialExpressionVectorParameter, -770, 20, parameter_name='Color',
                default_value=ue.LinearColor(1, 1, 1, 1))
    product = node(ue.MaterialExpressionMultiply, -370, -160)
    edit.connect_material_expressions(base, '', product, 'A')
    edit.connect_material_expressions(tint, '', product, 'B')
    if donor:
        fibers = node(ue.MaterialExpressionVectorParameter,-840,-1660,
                      parameter_name='Fiber',default_value=ue.LinearColor(.023,.016,.013,1))
        uv = node(ue.MaterialExpressionTextureCoordinate,-840,-1440)
        mask = node(ue.MaterialExpressionVertexColor,-840,-1230)
        load = node(ue.MaterialExpressionScalarParameter,-840,-1060,
                    parameter_name='Exertion',default_value=.18)
        ports = []
        for label in ('Complexion','Dye','Weights','Coord','Roots','Effort'):
            pin = ue.CustomInput()
            pin.set_editor_property('input_name',label)
            ports.append(pin)
        glaze = node(ue.MaterialExpressionCustom, -536, -1170,
                     description='Complexion, follicle density, perspiration',
                     inputs=ports, output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4, code="""
// The fine variation fades out beyond the portrait camera. It lives on the
// face UVs so it does not crawl across the cheek as the camera moves.
float2 cell=Coord*1560.;
float2 stepUV=fwidth(cell);
float detail=1.-smoothstep(.91,4.4,max(stepUV.x,stepUV.y));
float3 key=frac(float3(floor(cell).xyx)*float3(.1031,.103,.0973));
key+=dot(key,key.yzx+33.33);
float noise=(frac((key.x+key.y)*key.z)-.5)*detail;
float2 f=frac(cell*.207);
f=f*f*(3.-2.*f);
float2 b=floor(cell*.207);
float4 h=frac((b.x+float4(0.,1.,0.,1.))*.1031+(b.y+float4(0.,0.,1.,1.))*.9731);
h=frac((h+31.71)*h*(h+.13));
float fleck=lerp(lerp(h.x,h.y,f.x),lerp(h.z,h.w,f.x),f.y)-.5;

// Gradual coverage around the temples and sideburns replaces an opaque cap.
// Increase extinction with shaft density without turning stubble to a beard.
float2 slope=float2(Coord.x-.5,Coord.y-.37);
float2 fol=float2(abs(slope.x)*604.+56.*slope.y,slope.y*391.);
float scale=length(fwidth(fol));
float3 salt=frac(floor(fol).xyx*float3(.1031,.11369,.13787));
salt+=dot(salt,salt.yxz+19.19);
float strand=(frac((salt.x+salt.y)*salt.z)-.5)*(1.-smoothstep(1.4,4.3,scale));
float scalp=smoothstep(.011,.856,Roots+Roots*(1.-Roots)*(1.19*strand+.53*fleck));
float growth=max(Weights.y,Weights.z);
float beard=growth*(.90+.142*smoothstep(.18,.8,growth));
float brow=.775*pow(saturate(Weights.x*1.4),1.51);
float fuzz=max(brow,beard);
float pattern=.259*noise+.47*strand+.19*fleck;
float shade=max(fuzz+pattern*sqrt(saturate(fuzz*(1.-fuzz)))*1.44,scalp);
float3 pigment=Dye.rgb*lerp(.82,.50,scalp)*(1.+.29*noise+.31*strand+.17*fleck);
float3 skin=Complexion.rgb*(1.+.058*noise+.018*fleck);

// The forehead, nose, lips and cheekbones take the strongest highlights.
// We vary microsurface roughness instead of painting highlights into albedo.
float2 uv=float2(abs(Coord.x-.5),Coord.y);
float cheek=1.-smoothstep(.38,1.2,length((uv-float2(.144,.458))*float2(11.,15.)));
float forehead=1.-smoothstep(.4,1.33,length((uv-float2(0,.272))*float2(5.43,12.)));
float nose=1.-smoothstep(.32,1.2,length((uv-float2(0.,.426))*float2(18.,12.)));
float lips=1.-smoothstep(.38,1.12,length((uv-float2(0.,.572))*float2(11.,33.)));
// The lash line and the thin strip of moisture at the lower margin
// follow the skin UVs and remain attached throughout a blink.
float eyelid=smoothstep(.085,.099,uv.x)*(1.-smoothstep(.144,.156,uv.x));
float fold=uv.x-.121;
float span=max(.00095,fwidth(uv.y)*.56);
float lidShadow=eyelid*(1.-smoothstep(.00044,.0011+span,abs(uv.y-.3725-1.94*fold*fold)));
float tear=eyelid*(1.-smoothstep(.0002,.0009+span,abs(uv.y-.3853+.86*fold*fold)));
float zone=max(max(.88*cheek,forehead),nose);
float moisture=saturate(.07+Effort)*zone;
float bead=smoothstep(.19,.44,fleck+noise*.39)*detail*moisture;
skin*=1.+float3(.048,-.012,-.031)*Effort*cheek;
float rough=.529-.054*zone-.081*lips-.077*moisture+.046*fleck+.054*noise-.14*bead;
skin*=1.-.245*lidShadow*saturate(.0035/span);
skin*=1.+float3(.112,-.068,-.047)*tear*saturate(.0025/span);
rough=lerp(rough,.282,tear*saturate(.0032/span));
rough=lerp(rough,.657+.054*fleck,saturate(shade));
return float4(lerp(skin,pigment,saturate(shade)),rough);
""")
        for target, src in (('Complexion',product),('Dye',fibers),('Weights',mask),('Coord',uv),
                            ('Roots',mask),('Effort',load)):
            channel='A' if target=='Roots' else ''
            if not edit.connect_material_expressions(src, channel, glaze, target):
                raise RuntimeError('Missing ' + target)
        product=node(ue.MaterialExpressionComponentMask,-245,-1160,r=True,g=True,b=True,a=False)
        finish=node(ue.MaterialExpressionComponentMask,-245,-1010,r=False,g=False,b=False,a=True)
        for split in (product,finish):
            if not edit.connect_material_expressions(glaze,'',split,'Input'):
                raise RuntimeError('Unable to split complexion channels')
        assign(finish,prop.MP_ROUGHNESS)
    else:
        assign(node(ue.MaterialExpressionConstant, -340, 0, r=roughness), prop.MP_ROUGHNESS)
    assign(product, prop.MP_BASE_COLOR)
    # A restrained warm transmission component softens the transition at the
    # edge of a shadow, particularly across the nose and jaw under floodlights.
    style = next((getattr(ue.MaterialShadingModel, key) for key in dir(ue.MaterialShadingModel)
                  if 'PREINTEGRATED' in key), None)
    if style is not None:
        mat.set_editor_property('shading_model', style)
        warmth = node(ue.MaterialExpressionConstant3Vector,-520,-550,constant=ue.LinearColor(.14,.087,.061,1.))
        transmit = node(ue.MaterialExpressionMultiply, -210, -425)
        edit.connect_material_expressions(product, '', transmit, 'A')
        edit.connect_material_expressions(warmth, '', transmit, 'B')
        assign(transmit, prop.MP_SUBSURFACE_COLOR)
        assign(node(ue.MaterialExpressionConstant,-300,-330,r=.665),prop.MP_OPACITY)
    assign(node(ue.MaterialExpressionConstant, -340, 100, r=.34), prop.MP_SPECULAR)
    if normal:
        detail = layer(normal, '_N', sampler.SAMPLERTYPE_NORMAL, 240)
        assign(detail, prop.MP_NORMAL)
    if cavity:
        occ = layer(cavity, '_AO', sampler.SAMPLERTYPE_MASKS, 740)
        channel = node(ue.MaterialExpressionComponentMask, -560, 740, r=True, g=False, b=False, a=False)
        edit.connect_material_expressions(occ, '', channel, 'Input')
        assign(channel, prop.MP_AMBIENT_OCCLUSION)
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save ' + name)


def copy_skin(name, source, kind, srgb):
    # Stage a game texture so the cooked game never has an editor plugin mount.
    path=dest+'/'+name
    if assets.does_asset_exist(path):
        tex=assets.load_asset(path)
    else:
        original=ue.load_object(None,'/MetaHumanCharacter/Optional/BodyTextures/'+source+'.'+source.split('/')[-1])
        tex=tools.duplicate_asset(name,dest,original) if original else None
    if not tex:
        raise RuntimeError('Failed to prepare body material '+source)
    tex.set_editor_property('virtual_texture_streaming',False)
    tex.set_editor_property('compression_settings',kind)
    tex.set_editor_property('srgb',srgb)
    tex.set_editor_property('max_texture_size',2048)
    tex.set_editor_property('never_stream',True)
    assets.save_loaded_asset(tex,False)
    return tex


def make_body():
    comp=ue.TextureCompressionSettings
    base=copy_skin('CourtSkin','T_Skin_V1_Body_BC',comp.TC_DEFAULT,True)
    normal=copy_skin('CourtNormal','SurfaceDetail/T_Chr0005_Body_N',comp.TC_NORMALMAP,False)
    cavity=copy_skin('CourtCavity','SurfaceDetail/T_Chr0005_Body_Ca',comp.TC_MASKS,False)
    make_material('M_Athlete',base,normal,cavity,.51)
    ue.log('BP_BODY_MATERIAL '+base.get_name())


make_body()

slots = ['Home', 'Visitor'] + ['Tour%02d' % i for i in range(2,12)]
maps = {}
for slot in slots:
    if not (folder / (slot + '.bin')).exists():
        continue
    skin = load_map(slot + '_Skin')
    if not skin:
        raise RuntimeError('Missing face base color for ' + slot)
    maps[slot] = (skin, load_map(slot + '_N', normal=True), load_map(slot + '_AO', mask=True))
if 'Home' not in maps or 'Visitor' not in maps:
    raise RuntimeError('Prepare both starter athletes before building the master material')
make_material('M_TourFace', *maps['Home'], .487, 'Visitor', .09)
ue.log('BP_FACE_MATERIAL M_TourFace for %d players' % len(maps))


def make_eyes():
    # Polar coordinates come from the local XY projection of each eye in the game.
    name = 'M_Eyes'
    path = dest + '/' + name
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, dest, ue.Material, ue.MaterialFactoryNew())

    def node(cls, x, y, **attrs):
        expr = edit.create_material_expression(mat, cls, x, y)
        for k, v in attrs.items():
            expr.set_editor_property(k, v)
        return expr

    def pin(src, target, name):
        if not edit.connect_material_expressions(src, '', target, name):
            raise RuntimeError('Eye material, missing pin ' + name)

    def color(rgb, x, y):
        return node(ue.MaterialExpressionConstant3Vector, x, y,
                    constant=ue.LinearColor(*rgb, 1))
    uv = node(ue.MaterialExpressionTextureCoordinate, -1450, 0)
    tone = node(ue.MaterialExpressionVectorParameter, -1450, 220, parameter_name='Iris',
                default_value=ue.LinearColor(.079, .041, .017, 1.))
    pins = []
    radius = node(ue.MaterialExpressionScalarParameter, -1450, 410, parameter_name='PupilRadius',
                  default_value=.074)
    normal = node(ue.MaterialExpressionPixelNormalWS, -1450, 576)
    view = node(ue.MaterialExpressionCameraVectorWS, -1450, 745)
    for name in ('EyeUV', 'Pigment', 'Aperture', 'NormalWS', 'Observer'):
        item = ue.CustomInput()
        item.set_editor_property('input_name', name)
        pins.append(item)
    iris = node(ue.MaterialExpressionCustom, -820, 0, description='Cornea and iris',
                inputs=pins, output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code="""
float2 p=EyeUV-.5;
float r=length(p);
float angle=atan2(p.y,p.x);
float detail=1-smoothstep(.012,.044,length(fwidth(EyeUV)));
float streak=sin(43*angle+2*sin(12*angle+45*r));
streak+=.7*sin(108*angle+8*sin(13*angle-14*r));
streak+=.4*sin(217*angle+17*r);
float ring=1.-smoothstep(.156,.223,r);
float3 iris=Pigment.rgb*(.26+ring*(.89+.15*detail*streak));
float3 pupil=float3(.0018,.0013,.0013);
float border=clamp(.47*length(fwidth(EyeUV)),.007,.031);
float3 body=lerp(pupil,iris,smoothstep(Aperture-border,Aperture+border,r));
// Dense brown collarette at the root of the iris. Fade the detail at
// match distance where the pupil can be smaller than a pixel.
body+=float3(.029,.013,.004)*detail*smoothstep(Aperture,Aperture+.022,r)
        *(1.-smoothstep(Aperture+.026,Aperture+.064,r))*(1.+.21*streak);
float edge=1.-smoothstep(.195,.252,r);
body*=.42+.58*edge;
float3 white=float3(.405,.342,.321);
white*=.91-.23*smoothstep(.16,.46,r);
white*=.57+.43*smoothstep(-.164,.047,p.y);
body=lerp(body,white,smoothstep(.219,.253,r));
// Reflections use the corneal normal and the camera direction. They stay
// at the front of the eye as the iris turns. The longer reflection comes
// from the upper rim of the stadium. Let distant points integrate away.
float3 N=normalize(NormalWS);
float3 V=normalize(Observer);
float3 H=normalize(V+float3(.0,.0,.174));
float3 Rx=normalize(cross(H,abs(H.z)>.997?float3(0.,1.,0.):float3(0.,0.,1.)));
float3 Ry=cross(Rx,H);
float2 light=float2(dot(N,Rx),dot(N,Ry));
float size=length(fwidth(EyeUV));
float coverage=1.-smoothstep(.121,.329,size);
float a=length((light+float2(.113,-.014))*float2(.66,1.02));
float b=length((light-float2(.094,.053))*float2(.72,1.));
float spark=(1.-smoothstep(.018,.085+.29*size,a))
         +.39*(1.-smoothstep(.005,.051+.20*size,b));
float wet=.053*pow(1.-saturate(dot(N,V)),2.);
return body+wet+float3(.71,.79,.804)*spark*coverage*
       (.58+.42*detail)*smoothstep(.68,.92,dot(N,H));
""")
    pin(uv, iris, 'EyeUV')
    pin(tone, iris, 'Pigment')
    pin(radius, iris, 'Aperture')
    pin(normal, iris, 'NormalWS')
    pin(view, iris, 'Observer')
    edit.connect_material_property(iris, '', ue.MaterialProperty.MP_BASE_COLOR)
    # Soft reflection from the open court, visible even below a cap.
    bounce = node(ue.MaterialExpressionMultiply, -309, -237, const_b=.062)
    pin(iris, bounce, 'A')
    edit.connect_material_property(bounce, '', ue.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.connect_material_property(node(ue.MaterialExpressionConstant, -250, 210, r=.204),
                                   '', ue.MaterialProperty.MP_ROUGHNESS)
    edit.connect_material_property(node(ue.MaterialExpressionConstant, -250, 300, r=.51),
                                   '', ue.MaterialProperty.MP_SPECULAR)
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save eye material')


def make_strands():
    path = dest + '/M_Hair'
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_Hair', dest, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)
    vertex = edit.create_material_expression(mat, ue.MaterialExpressionVertexColor, -450, 0)
    edit.connect_material_property(vertex, '', ue.MaterialProperty.MP_BASE_COLOR)
    for index, (port, value) in enumerate(((ue.MaterialProperty.MP_ROUGHNESS, .565),
                                           (ue.MaterialProperty.MP_SPECULAR, .202))):
        knob = edit.create_material_expression(mat, ue.MaterialExpressionConstant, -410, 290+125*index)
        knob.set_editor_property('r', value)
        edit.connect_material_property(knob, '', port)
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save groom material')


make_eyes()
make_strands()

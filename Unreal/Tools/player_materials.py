"""Import the locally prepared player maps into Unreal. No external services."""
from pathlib import Path
from runpy import run_path
import unreal as ue

folder = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / 'Players'
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary
dest = '/Game/HarbourPlayers'
if not assets.does_directory_exist(dest):
    assets.make_directory(dest)


shaders = folder.parents[1] / 'Tools' / 'AthleteShaders'


def programme(file):
    return (shaders / (file + '.hlsl')).read_text(encoding='utf-8')


def performer_map(name, relative, compression, srgb, size=1024):
    return copy_skin(name, 'Lookdev_UHM/' + relative, compression, srgb, size)


def rig_inputs(names):
    pins = []
    for name in names:
        pin = ue.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    return pins


def link(src, dest_node, slot, channel=''):
    if not edit.connect_material_expressions(src, channel, dest_node, slot):
        raise RuntimeError('Unable to connect ' + slot)


def skin_motion(node, uv, act, maps):
    if not maps:
        motion = node(ue.MaterialExpressionCustom, -1740, -2720, description='Tour expressions',
                      inputs=rig_inputs(('Coord', 'Act', 'Raised')),
                      output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4,
                      code=programme('TourFolds'))
        link(uv, motion, 'Coord')
        link(act, motion, 'Act')
        link(act, motion, 'Raised', 'A')
        return motion
    pull = node(ue.MaterialExpressionVectorParameter, -1950, -3120, parameter_name='CheekPull',
                default_value=ue.LinearColor(0., 0., 0., 0.))
    bounds = node(ue.MaterialExpressionCustom, -2360, -2350, description='Central face UVs',
                  inputs=rig_inputs(('Coord',)), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT2,
                  code='return saturate(Coord*2.-float2(.5,.34375));')
    link(uv, bounds, 'Coord')
    labels = ('Coord', 'Press', 'PressHeat', 'Lift', 'LiftHeat', 'Act', 'Raised', 'Pull', 'Blow')
    motion = node(ue.MaterialExpressionCustom, -1220, -2740, description='Cheek and brow tension',
                  inputs=rig_inputs(labels), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4,
                  code=programme('SkinMotion'))
    for j, label in enumerate(('Press', 'Lift')):
        layer = node(ue.MaterialExpressionTextureSampleParameter2D, -1830, -2660+320*j,
                     parameter_name=label, texture=maps[j],
                     sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        link(bounds, layer, 'UVs')
        link(layer, motion, label)
        link(layer, motion, label+'Heat', 'A')
    link(uv, motion, 'Coord')
    link(act, motion, 'Act')
    link(act, motion, 'Raised', 'A')
    link(pull, motion, 'Pull')
    link(pull, motion, 'Blow', 'A')
    return motion


def skin_normal(node, detail, face, uv, use, act, beads, motion, arm):
    repeat = 5.47 if face else 13.9
    tile = node(ue.MaterialExpressionTextureCoordinate, -1670, 1350, u_tiling=repeat, v_tiling=repeat)
    micro = node(ue.MaterialExpressionTextureSample, -1350, 1350, texture=grain,
                 sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(tile, micro, 'UVs')
    if face:
        pins = rig_inputs(('Detail', 'Micro', 'Coord', 'Act', 'Raised', 'Beads', 'Motion'))
        pores = node(ue.MaterialExpressionCustom, -653, 1540, description='Pores and expression folds',
                     inputs=pins, output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=programme('FaceNormal'))
        link(uv, pores, 'Coord')
        link(act, pores, 'Act')
        link(act, pores, 'Raised', 'A')
        link(beads, pores, 'Beads')
        link(motion, pores, 'Motion')
    elif arm:
        pores = node(ue.MaterialExpressionCustom, -650, 1140, description='Moving limb relief',
                     inputs=rig_inputs(('Detail', 'Micro', 'Coord', 'Field', 'Position')),
                     output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=programme('ArmNormal'))
        link(uv, pores, 'Coord')
        link(arm, pores, 'Field')
        link(node(ue.MaterialExpressionWorldPosition, -1390, 1800), pores, 'Position')
    else:
        pores = node(ue.MaterialExpressionCustom, -650, 1140, description='Fine arm and leg texture',
                     inputs=rig_inputs(('Detail', 'Micro')), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3,
                     code='return normalize(float3(Detail.xy*1.22+Micro.xy*.347, max(.31,Detail.z)));')
    link(micro, use, 'Micro')
    link(detail, pores, 'Detail')
    link(micro, pores, 'Micro')
    return pores


def make_dental():
    comp = ue.TextureCompressionSettings
    base = performer_map('Enamel', 'Teeth/Textures/T_Teeth_BaseColor', comp.TC_DEFAULT, True)
    normal = performer_map('ToothDetail', 'Teeth/Textures/T_Teeth_Normal', comp.TC_NORMALMAP, False)
    masks = performer_map('ToothRegions', 'Teeth/Textures/T_Teeth_Masks_002', comp.TC_DEFAULT, False, 512)
    path = dest + '/M_Dental'
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_Dental', dest, ue.Material, ue.MaterialFactoryNew())

    def put(cls, x, y, **kwargs):
        obj = edit.create_material_expression(mat, cls, x, y)
        for key, value in kwargs.items():
            obj.set_editor_property(key, value)
        return obj

    pigment = put(ue.MaterialExpressionTextureSample, -1130, -360, texture=base,
                  sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_COLOR)
    relief = put(ue.MaterialExpressionTextureSample, -760, 320, texture=normal,
                 sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    regions = put(ue.MaterialExpressionTextureSample, -1140, 284, texture=masks,
                  sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    opening = put(ue.MaterialExpressionScalarParameter, -1130, -35, parameter_name='Opening', default_value=.13)
    exposure = put(ue.MaterialExpressionTextureCoordinate, -1130, 130, coordinate_index=1)
    light = put(ue.MaterialExpressionCustom, -633, -278, description='Reflected light inside the mouth',
                inputs=rig_inputs(('Pigment', 'Gap', 'Exposure', 'AnatomyMask')),
                output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4,
                code=programme('Enamel'))
    link(exposure, light, 'Exposure')
    link(pigment, light, 'Pigment')
    link(opening, light, 'Gap')
    link(regions, light, 'AnatomyMask')
    color = put(ue.MaterialExpressionComponentMask, -400, -265, r=True, g=True, b=True, a=False)
    wet = put(ue.MaterialExpressionComponentMask, -602, 30, r=False, g=False, b=False, a=True)
    link(light, color, 'Input')
    link(light, wet, 'Input')
    finish = put(ue.MaterialExpressionLinearInterpolate, -298, -35, const_a=.528, const_b=.277)
    gloss = put(ue.MaterialExpressionMultiply, -298, 183, const_b=.159)
    link(wet, finish, 'Alpha')
    link(wet, gloss, 'A')
    prop = ue.MaterialProperty
    for source, port in ((color, prop.MP_BASE_COLOR), (relief, prop.MP_NORMAL),
                         (finish, prop.MP_ROUGHNESS), (gloss, prop.MP_SPECULAR)):
        if not edit.connect_material_property(source, '', port):
            raise RuntimeError('Missing dental channel')
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save dental material')


def load_map(name, normal=False, mask=False, relief=False):
    args = ue.SystemLibrary.get_command_line()
    reuse = '-KeepMaps' in args and not (relief and '-RefreshRelief' in args)
    if reuse and assets.does_asset_exist(dest + '/' + name):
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
    if relief:
        compression = ue.TextureCompressionSettings.TC_BC7
        out.set_editor_property('never_stream', True)
    out.set_editor_property('compression_settings', compression)
    out.set_editor_property('srgb', not (normal or mask or relief))
    out.set_editor_property('max_texture_size', 2048)
    assets.save_loaded_asset(out, False)
    return out


def make_material(name, skin, normal, cavity, roughness, donor=None, weight=0., relief=None, anatomy=False):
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
    act = beads = motion = arm = None
    uv = node(ue.MaterialExpressionTextureCoordinate,-840,-1440)
    load = node(ue.MaterialExpressionScalarParameter,-840,-1060,
                parameter_name='Exertion',default_value=.18)
    edge = node(ue.MaterialExpressionFresnel,-1070,-2080)
    if donor:
        fibers = node(ue.MaterialExpressionVectorParameter,-840,-1660,
                      parameter_name='Fiber',default_value=ue.LinearColor(.023,.016,.013,1))
        mask = node(ue.MaterialExpressionVertexColor,-840,-1230)
        visibility = node(ue.MaterialExpressionTextureCoordinate, -1270, -1680, coordinate_index=1)
        act = node(ue.MaterialExpressionVectorParameter, -1230, 1850, parameter_name='Expression',
                   default_value=ue.LinearColor(0., 0., 0., 0.))
        beads = node(ue.MaterialExpressionCustom, -1190, -2280, description='Moisture on the skin',
                     inputs=rig_inputs(('Coord', 'Effort', 'LeftDrop', 'LeftTrail', 'RightDrop', 'RightTrail')),
                     output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=programme('Sweat'))
        for i, side in enumerate(('Left', 'Right')):
            path = node(ue.MaterialExpressionVectorParameter, -1840, -2130+285*i,
                        parameter_name=side+'Drop', default_value=ue.LinearColor(0., 0., 0., 0.))
            link(path, beads, side+'Drop')
            link(path, beads, side+'Trail', 'A')
        link(uv, beads, 'Coord')
        link(load, beads, 'Effort')
        motion = skin_motion(node, uv, act, relief)
        ports = rig_inputs(('Complexion', 'Dye', 'Weights', 'Coord', 'Roots', 'Effort', 'Visibility',
                            'Micro', 'Glance', 'Beads', 'Motion'))
        glaze = node(ue.MaterialExpressionCustom, -536, -1170,
                     description='Complexion, follicle density, perspiration',
                     inputs=ports, output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4, code=programme('Complexion'))
        link(motion, glaze, 'Motion')
        for target, src in (('Complexion',product),('Dye',fibers),('Weights',mask),('Coord',uv),
                            ('Roots',mask),('Effort',load),('Visibility',visibility),('Glance',edge),('Beads',beads)):
            channel='A' if target=='Roots' else ''
            if not edit.connect_material_expressions(src, channel, glaze, target):
                raise RuntimeError('Missing ' + target)
    else:
        if anatomy:
            limb = node(ue.MaterialExpressionTextureCoordinate, -2140, -1650, coordinate_index=3)
            values = node(ue.MaterialExpressionVertexColor, -2120, -1440)
            arm = node(ue.MaterialExpressionCustom, -1640, -1530, description='Limb tension and contact',
                       inputs=rig_inputs(('Anatomy', 'State', 'Edge')),
                       output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3, code=programme('ArmField'))
            link(limb, arm, 'Anatomy')
            link(values, arm, 'State')
            link(values, arm, 'Edge', 'A')
        glaze = node(ue.MaterialExpressionCustom, -536, -1170, description='Limb skin and heat',
                     inputs=rig_inputs(('Base', 'Coord', 'Micro', 'Activity', 'Dry', 'Glance', 'Field', 'Site')),
                     output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4, code=programme('BodySurface'))
        field = arm or node(ue.MaterialExpressionConstant3Vector, -1020, -490,
                            constant=ue.LinearColor(0., 0., 0., 0.))
        link(field, glaze, 'Field')
        site = limb if anatomy else node(ue.MaterialExpressionConstant2Vector, -1020, -382)
        link(site, glaze, 'Site')
        link(product, glaze, 'Base')
        link(uv, glaze, 'Coord')
        link(load, glaze, 'Activity')
        link(edge, glaze, 'Glance')
        link(node(ue.MaterialExpressionConstant, -1040, -650, r=roughness), glaze, 'Dry')
    product = node(ue.MaterialExpressionComponentMask, -245, -1160, r=True, g=True, b=True, a=False)
    finish = node(ue.MaterialExpressionComponentMask, -245, -1010, r=False, g=False, b=False, a=True)
    for split in (product, finish):
        link(glaze, split, 'Input')
    assign(finish, prop.MP_ROUGHNESS)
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
    if donor:
        # Keep ambient specular from filling deep folds and the contact
        # between jaw and shoulder with a bright contour.
        spec = node(ue.MaterialExpressionCustom, -354, 240, description='Sheltered skin',
                    inputs=rig_inputs(('Visible',)), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT1,
                    code='return .372*(1.-.818*saturate(.73*Visible.x+1.04*Visible.y));')
        link(visibility, spec, 'Visible')
    elif arm:
        spec = node(ue.MaterialExpressionCustom, -373, 310, description='Cuff shadow',
                    inputs=rig_inputs(('Field',)), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT1,
                    code='return .373*(1.-.874*Field.g);')
        link(arm, spec, 'Field')
    else:
        spec = node(ue.MaterialExpressionConstant, -340, 100, r=.373)
    assign(spec, prop.MP_SPECULAR)
    if normal:
        detail = layer(normal, '_N', sampler.SAMPLERTYPE_NORMAL, 240)
        assign(skin_normal(node, detail, bool(donor), uv, glaze, act, beads, motion, arm), prop.MP_NORMAL)
    if cavity:
        occ = layer(cavity, '_AO', sampler.SAMPLERTYPE_MASKS, 740)
        channel = node(ue.MaterialExpressionComponentMask, -560, 740, r=True, g=False, b=False, a=False)
        edit.connect_material_expressions(occ, '', channel, 'Input')
        assign(channel, prop.MP_AMBIENT_OCCLUSION)
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save ' + name)


def copy_skin(name, source, kind, srgb, size=2048):
    # Stage a game texture so the cooked game never has an editor plugin mount.
    path=dest+'/'+name
    if assets.does_asset_exist(path):
        tex=assets.load_asset(path)
    else:
        root = '/MetaHumanCharacter/' if source.startswith('Lookdev_') else '/MetaHumanCharacter/Optional/BodyTextures/'
        original=ue.load_object(None,root+source+'.'+source.split('/')[-1])
        tex=tools.duplicate_asset(name,dest,original) if original else None
    if not tex:
        raise RuntimeError('Failed to prepare body material '+source)
    tex.set_editor_property('virtual_texture_streaming',False)
    tex.set_editor_property('compression_settings',kind)
    tex.set_editor_property('srgb',srgb)
    tex.set_editor_property('max_texture_size',size)
    tex.set_editor_property('never_stream',True)
    assets.save_loaded_asset(tex,False)
    return tex


def make_body():
    comp=ue.TextureCompressionSettings
    base=copy_skin('CourtSkin','T_Skin_V1_Body_BC',comp.TC_DEFAULT,True)
    normal=copy_skin('CourtNormal','SurfaceDetail/T_Chr0005_Body_N',comp.TC_NORMALMAP,False)
    cavity=copy_skin('CourtCavity','SurfaceDetail/T_Chr0005_Body_Ca',comp.TC_MASKS,False)
    velocity = run_path(str(shaders.parent / 'mesh_velocity.py'))['write_deformation']
    for name in ('M_Athlete', 'M_FinalistBody'):
        make_material(name, base, normal, cavity, .503, anatomy=name == 'M_FinalistBody')
        velocity(dest + '/' + name)
    ue.log('BP_BODY_MATERIAL '+base.get_name())


grain = performer_map('SkinGrain', 'Common/Textures/T_MicroDetail001_N',
                      ue.TextureCompressionSettings.TC_NORMALMAP, False)
make_body()
make_dental()

slots = ['Home', 'Visitor'] + ['Tour%02d' % i for i in range(2,12)]
maps = {}
for slot in slots:
    if not (folder / (slot + '.bin')).exists():
        continue
    skin = load_map(slot + '_Skin')
    if not skin:
        raise RuntimeError('Missing face base color for ' + slot)
    surface = (skin, load_map(slot + '_N', normal=True), load_map(slot + '_AO', mask=True))
    if not all(surface):
        raise RuntimeError('Incomplete skin textures for ' + slot)
    # Load both layers of each finalist with the head. A close-up can be
    # the first frame after a cut and a procedural mesh has no streaming
    # UV-density data to predict a zoom from the upper stand.
    if slot in ('Home', 'Tour04', 'Tour07', 'Tour08'):
        for texture in surface:
            if not texture.get_editor_property('never_stream'):
                texture.set_editor_property('never_stream', True)
                if not assets.save_loaded_asset(texture, False):
                    raise RuntimeError('Could not keep ' + texture.get_name() + ' resident')
    maps[slot] = surface
if 'Home' not in maps or 'Visitor' not in maps:
    raise RuntimeError('Prepare both starter athletes before building the master material')
make_material('M_TourFace', *maps['Home'], .487, 'Visitor', .09)
if (folder / 'Home_Press.png').exists():
    for slot in ('Home', 'Tour07'):
        layers = [load_map(slot+'_'+layer, relief=True) for layer in ('Press', 'Lift')]
        if not all(layers):
            raise RuntimeError('Run fit_skin.py before rebuilding the finalist materials')
        if slot == 'Home':
            make_material('M_Finals', *maps['Home'], .487, 'Visitor', .09, layers)
ue.log('BP_FACE_MATERIAL M_TourFace for %d players' % len(maps))


def make_eyes():
    # The iris turns in the socket and each lid casts its own moving shadow.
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

    uv = node(ue.MaterialExpressionTextureCoordinate, -1450, 0)
    tone = node(ue.MaterialExpressionVectorParameter, -1450, 220, parameter_name='Iris',
                default_value=ue.LinearColor(.079, .041, .017, 1.))
    pins = []
    radius = node(ue.MaterialExpressionScalarParameter, -1450, 410, parameter_name='PupilRadius',
                  default_value=.074)
    normal = node(ue.MaterialExpressionPixelNormalWS, -1450, 576)
    view = node(ue.MaterialExpressionCameraVectorWS, -1450, 745)
    for name in ('EyeUV', 'Pigment', 'Aperture', 'NormalWS', 'Observer', 'Sclera', 'IrisMap', 'Rim',
                 'Position', 'HeadRay', 'Visor'):
        item = ue.CustomInput()
        item.set_editor_property('input_name', name)
        pins.append(item)
    iris = node(ue.MaterialExpressionCustom, -820, 0, description='Cornea and iris',
                inputs=pins, output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4, code=programme('Cornea'))
    sampler = ue.MaterialSamplerType
    comp = ue.TextureCompressionSettings
    atlas = node(ue.MaterialExpressionTextureCoordinate, -1960, 1010, coordinate_index=1)
    sclera = node(ue.MaterialExpressionTextureSample, -1530, 995,
                  texture=performer_map('Sclera', 'Eye/Textures/T_EyeSclera_D', comp.TC_DEFAULT, True),
                  sampler_type=sampler.SAMPLERTYPE_COLOR)
    pin(atlas, sclera, 'UVs')
    axis = node(ue.MaterialExpressionVectorParameter, -3130, 1080, parameter_name='IrisAxis',
                default_value=ue.LinearColor(1., 0., 0., 0.))
    refracted = node(ue.MaterialExpressionCustom, -3420, 1590, description='Wet surface',
                     inputs=rig_inputs(('EyeNormal', 'Observer')),
                     output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3,
                     code='return refract(-normalize(Observer),normalize(EyeNormal),.7485);')
    pin(normal, refracted, 'EyeNormal')
    pin(view, refracted, 'Observer')
    local = node(ue.MaterialExpressionTransform, -3070, 1470,
                 transform_source_type=ue.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                 transform_type=ue.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    pin(refracted, local, 'Input')
    bed = node(ue.MaterialExpressionCustom, -2580, 1390, description='Recessed iris',
               inputs=rig_inputs(('Coord', 'Axis', 'Ray')),
               output_type=ue.CustomMaterialOutputType.CMOT_FLOAT2, code=programme('IrisDepth'))
    pin(uv, bed, 'Coord')
    pin(axis, bed, 'Axis')
    pin(local, bed, 'Ray')
    pupil = node(ue.MaterialExpressionCustom, -2060, 1430, description='Radial iris projection',
                 inputs=rig_inputs(('Eye',)), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT2,
                 code='return clamp(.5+(Eye-.5)*1.92,.005,.995);')
    pin(bed, pupil, 'Eye')
    radial = node(ue.MaterialExpressionTextureSample, -1480, 1310,
                  texture=performer_map('IrisRings', 'Eye/Textures/Iris/T_Iris_A_M', comp.TC_MASKS, False),
                  sampler_type=sampler.SAMPLERTYPE_MASKS)
    pin(pupil, radial, 'UVs')
    pin(sclera, iris, 'Sclera')
    pin(radial, iris, 'IrisMap')
    rim = node(ue.MaterialExpressionVertexColor, -1420, 1740)
    pin(rim, iris, 'Rim')
    pin(bed, iris, 'EyeUV')
    pin(tone, iris, 'Pigment')
    pin(radius, iris, 'Aperture')
    pin(normal, iris, 'NormalWS')
    pin(view, iris, 'Observer')
    pin(node(ue.MaterialExpressionWorldPosition, -1420, 1940), iris, 'Position')
    reflected = node(ue.MaterialExpressionReflectionVectorWS, -1840, 2160)
    head_ray = node(ue.MaterialExpressionTransform, -1410, 2160,
                    transform_source_type=ue.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                    transform_type=ue.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    pin(reflected, head_ray, 'Input')
    pin(head_ray, iris, 'HeadRay')
    visor = node(ue.MaterialExpressionVectorParameter, -1410, 2360, parameter_name='Visor',
                 default_value=ue.LinearColor(2., 0., 0., 1.))
    pin(visor, iris, 'Visor')
    color = node(ue.MaterialExpressionComponentMask, -333, -113, r=True, g=True, b=True, a=False)
    pin(iris, color, 'Input')
    # A shadow on the iris must not extinguish an opening reflected in the tear film.
    bounce = node(ue.MaterialExpressionCustom, -452, -389, description='Open court reflections',
                  inputs=rig_inputs(('Surface',)), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3,
                  code='return Surface.rgb*.11+float3(.841,.943,1.)*Surface.a;')
    pin(iris, bounce, 'Surface')
    if not edit.connect_material_property(color, '', ue.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError('Cannot set wet eye colour')
    if not edit.connect_material_property(bounce, '', ue.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Cannot set cornea reflections')
    # Let the same sun and fill that move over the cheeks catch the wet
    # cornea. Use the surface UV, before refraction into the iris plane.
    finish = node(ue.MaterialExpressionCustom, -791, 279, description='Tear film',
                  inputs=rig_inputs(('EyeUV', 'Rim')), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT2,
                  code=programme('TearFilm'))
    pin(uv, finish, 'EyeUV')
    pin(rim, finish, 'Rim')
    for index, prop in enumerate((ue.MaterialProperty.MP_ROUGHNESS, ue.MaterialProperty.MP_SPECULAR)):
        channel = node(ue.MaterialExpressionComponentMask, -324, 233+178*index,
                       r=index == 0, g=index == 1, b=False, a=False)
        pin(finish, channel, 'Input')
        if not edit.connect_material_property(channel, '', prop):
            raise RuntimeError('Cannot set tear film ' + str(prop))
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save eye material')


def make_strands(fitted=False):
    name = 'M_CourtHair' if fitted else 'M_Hair'
    path = dest + '/' + name
    if assets.does_asset_exist(path):
        mat = assets.load_asset(path)
        edit.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, dest, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)

    def node(cls, x, y, **attrs):
        expr = edit.create_material_expression(mat, cls, x, y)
        for k, v in attrs.items():
            expr.set_editor_property(k, v)
        return expr

    def wire(source, dest_node, pin):
        if not edit.connect_material_expressions(source, '', dest_node, pin):
            raise RuntimeError(name + ' missing input ' + pin)

    color = node(ue.MaterialExpressionVertexColor, -1300, -80)
    if fitted:
        direction = node(ue.MaterialExpressionConstant3Vector, -1775, 522,
                         constant=ue.LinearColor(1., 0., 0., 0.))
        axis = node(ue.MaterialExpressionTransform, -1300, 524,
                    transform_source_type=ue.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT,
                    transform_type=ue.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        wire(direction, axis, 'Input')
        feeds = {
            'Coord': node(ue.MaterialExpressionTextureCoordinate, -1300, -270),
            'Pigment': color,
            'NormalWS': node(ue.MaterialExpressionPixelNormalWS, -1300, 111),
            'Observer': node(ue.MaterialExpressionCameraVectorWS, -1300, 316),
            'Axis': axis,
        }
        light = node(ue.MaterialExpressionCustom, -765, -60, description='Lengthwise sheen',
                     inputs=rig_inputs(feeds), output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4,
                     code=programme('HairSheen'))
        for pin, source in feeds.items():
            wire(source, light, pin)
        color = node(ue.MaterialExpressionComponentMask, -335, -86, r=True, g=True, b=True, a=False)
        rough = node(ue.MaterialExpressionComponentMask, -335, 125, r=False, g=False, b=False, a=True)
        wire(light, color, 'Input')
        wire(light, rough, 'Input')
    else:
        rough = node(ue.MaterialExpressionConstant, -335, 125, r=.565)
    spec = node(ue.MaterialExpressionConstant, -335, 330, r=.121 if fitted else .202)
    for port, source in ((ue.MaterialProperty.MP_BASE_COLOR, color),
                         (ue.MaterialProperty.MP_ROUGHNESS, rough),
                         (ue.MaterialProperty.MP_SPECULAR, spec)):
        if not edit.connect_material_property(source, '', port):
            raise RuntimeError(name + ' cannot set ' + str(port))
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError('Cannot save ' + name)


make_eyes()
make_strands()
make_strands(fitted=True)

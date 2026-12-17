"""Run once in Unreal Editor's Python commandlet. Use only on the generated assets."""
from pathlib import Path
import unreal as ue

source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/'Tools'
destination = '/Game/Harbour'
tools = ue.AssetToolsHelpers.get_asset_tools()
edit = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
if not assets.does_directory_exist(destination):
    assets.make_directory(destination)

def texture(name):
    path = destination+'/'+name
    if not assets.does_asset_exist(path):
        request = ue.AssetImportTask()
        for key, value in dict(filename=str(source/(name+'.png')), automated=True,
                              destination_path=destination, save=True).items():
            request.set_editor_property(key, value)
        tools.import_asset_tasks([request])
    result = assets.load_asset(path)
    if not result:
        raise RuntimeError('Cannot import '+name)
    return result

def material(name, roughness, image=None, luminous=0):
    path = destination+'/'+name
    if assets.does_asset_exist(path):
        return
    mat = tools.create_asset(name,destination,ue.Material,ue.MaterialFactoryNew())
    def expression(cls,x,y,**kwargs):
        node = edit.create_material_expression(mat,cls,x,y)
        for prop,value in kwargs.items():
            node.set_editor_property(prop,value)
        return node
    def multiply(left,right,y):
        out = expression(ue.MaterialExpressionMultiply,-345,y)
        edit.connect_material_expressions(left,'',out,'A')
        edit.connect_material_expressions(right,'',out,'B')
        return out
    color = expression(ue.MaterialExpressionVectorParameter,-820,-160,
                       parameter_name='Color',default_value=ue.LinearColor(1,1,1,1))
    result = color
    if image:
        pixel = expression(ue.MaterialExpressionTextureSample,-820,130,texture=texture(image))
        result = multiply(color,pixel,-80)
    if name == 'M_MatchKit':
        # Cloth panels, binding and piping share topology and one draw call.
        vertex = expression(ue.MaterialExpressionVertexColor,-820,370)
        mixed = expression(ue.MaterialExpressionMultiply,-160,100)
        edit.connect_material_expressions(result,'',mixed,'A')
        edit.connect_material_expressions(vertex,'',mixed,'B')
        result = mixed
        mat.set_editor_property('two_sided',True)
    # Use the baked wear map and the fine, repeating aggregate together.
    if name == 'M_Acrylic':
        uv = expression(ue.MaterialExpressionTextureCoordinate,-1280,390,u_tiling=19.0,v_tiling=29.0)
        fine = expression(ue.MaterialExpressionTextureSample,-990,390,texture=texture('Grit'))
        edit.connect_material_expressions(uv,'',fine,'UVs')
        result = multiply(result,fine,460)
    if name == 'M_Seats':
        # Packed by HarbourCourt. Red stores baked shading, green the amount
        # of motion, blue the phase of the seated spectator.
        vertex=expression(ue.MaterialExpressionVertexColor,-1200,125)
        def connect(a,op,b,slot):
            if not edit.connect_material_expressions(a,op,b,slot):
                raise RuntimeError('Unconnected crowd input '+op+' '+slot)
        shading=expression(ue.MaterialExpressionMultiply,-460,50)
        connect(vertex,'R',shading,'A')
        connect(color,'',shading,'B')
        result=shading
        clock=expression(ue.MaterialExpressionTime,-1200,460)
        phase=expression(ue.MaterialExpressionAdd,-930,410)
        connect(clock,'',phase,'A')
        connect(vertex,'B',phase,'B')
        wave=expression(ue.MaterialExpressionSine,-720,480,period=2.7)
        connect(phase,'',wave,'')
        sway=expression(ue.MaterialExpressionMultiply,-550,525)
        connect(vertex,'G',sway,'A')
        connect(wave,'',sway,'B')
        offset=expression(ue.MaterialExpressionConstant3Vector,-630,740,constant=ue.LinearColor(1.6,3.2,1.3,1))
        motion=multiply(sway,offset,690)
        edit.connect_material_property(motion,'',ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    if name == 'M_Cord':
        mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property('two_sided',True)
        coverage=expression(ue.MaterialExpressionTextureSample,-680,320,texture=texture('CordCoverage'))
        if not edit.connect_material_property(coverage,'R',ue.MaterialProperty.MP_OPACITY):
            raise RuntimeError('Net opacity input failed')
        edit.connect_material_property(color,'',ue.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        edit.connect_material_property(result,'',ue.MaterialProperty.MP_BASE_COLOR)
    spec = expression(ue.MaterialExpressionConstant,-365,230,r=roughness)
    edit.connect_material_property(spec,'',ue.MaterialProperty.MP_ROUGHNESS)
    if luminous:
        amount = expression(ue.MaterialExpressionConstant,-500,490,r=luminous)
        glow = multiply(result,amount,390)
        edit.connect_material_property(glow,'',ue.MaterialProperty.MP_EMISSIVE_COLOR)
    # The headless import saves the graph. Unreal compiles it on first use.
    if not assets.save_loaded_asset(mat,False):
        raise RuntimeError('Cannot save '+name)

material('M_Skin',.58,'Skin')
material('M_Felt',.94,'Felt',.32)
material('M_Court',.83,'Grit')
material('M_Club',.72)
material('M_Acrylic',.79,'Baseline')
material('M_Knit',.77,'Pique')
material('M_MatchKit',.69,'Pique')
material('M_Beacon',.44,luminous=3.2)
material('M_Cord',.98)
material('M_Seats',.92)
ue.log('BREAKPOINT_MATERIALS_READY')

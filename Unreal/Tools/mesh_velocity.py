"""Keep the previous-frame deformation pass when regenerating moving materials."""
import unreal as ue

assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
port = ue.MaterialProperty


def write_deformation(path):
    if not assets.does_asset_exist(path):
        if path.endswith('M_Athlete'):
            return  # The player workshop runs after court preparation.
        raise RuntimeError('Missing motion material '+path)
    mat=assets.load_asset(path)
    if edit.get_material_property_input_node(mat,port.MP_WORLD_POSITION_OFFSET):
        return

    def node(kind,x,y,**props):
        value=edit.create_material_expression(mat,kind,x,y)
        for field,item in props.items():
            value.set_editor_property(field,item)
        return value

    def join(source,pin,destination,label):
        if not edit.connect_material_expressions(source,pin,destination,label):
            raise RuntimeError('Could not bind deformation to '+label)

    # Current positions are already posed. Only the previous-frame branch
    # receives an offset, so the court and the shadow pass never move.
    xy=node(ue.MaterialExpressionTextureCoordinate,-1620,815,coordinate_index=1)
    zw=node(ue.MaterialExpressionTextureCoordinate,-1620,1065,coordinate_index=2)
    z=node(ue.MaterialExpressionComponentMask,-1280,1065,r=True,g=False,b=False,a=False)
    join(zw,'',z,'')
    direction=node(ue.MaterialExpressionAppendVector,-903,854)
    join(xy,'',direction,'A')
    join(z,'',direction,'B')
    current=node(ue.MaterialExpressionConstant3Vector,-868,666,constant=ue.LinearColor(0,0,0,0))
    switch=node(ue.MaterialExpressionPreviousFrameSwitch,-413,791)
    pins=edit.get_material_expression_input_names(switch)
    if len(pins)!=2:
        raise RuntimeError('Invalid motion inputs')
    join(current,'',switch,str(pins[0]))
    join(direction,'',switch,str(pins[1]))
    if not edit.connect_material_property(switch,'',port.MP_WORLD_POSITION_OFFSET):
        raise RuntimeError('No motion output on '+path)
    if not assets.save_loaded_asset(mat,False):
        raise RuntimeError('Cannot save motion material '+path)
    ue.log('BP_MOTION '+path)

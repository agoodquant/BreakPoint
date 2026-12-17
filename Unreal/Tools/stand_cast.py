"""Import material colour for the eight additional local grandstand profiles."""
from pathlib import Path
import unreal as ue

folder=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))/'StandCast'
tools=ue.AssetToolsHelpers.get_asset_tools()
assets=ue.EditorAssetLibrary
dest='/Game/HarbourPlayers'
if not assets.does_directory_exist(dest):
    assets.make_directory(dest)
for index in range(8):
    name=f'Seat{index:02}_Skin'
    path=folder/(name+'.png')
    if not path.exists():
        raise RuntimeError('Need local crowd bake '+str(path))
    task=ue.AssetImportTask()
    for key,value in dict(filename=str(path),destination_path=dest,destination_name=name,
                          save=True,automated=True,replace_existing=True).items():
        task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    tex=assets.load_asset(dest+'/'+name)
    if not tex:
        raise RuntimeError('Could not import '+name)
    tex.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_DEFAULT)
    tex.set_editor_property('virtual_texture_streaming',False)
    tex.set_editor_property('srgb',True)
    tex.set_editor_property('max_texture_size',1024)
    if not assets.save_loaded_asset(tex,False):
        raise RuntimeError('Could not save '+name)
    ue.log('BP_CAST imported '+name)

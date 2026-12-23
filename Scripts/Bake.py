import unreal as u
for volumetric,name in ((False,'T_Field'),(True,'T_Inversion')):
    path='/Game/Falcon/'+name
    if not u.EditorAssetLibrary.does_asset_exist(path):
        tex=u.FalconMode.bake_field(volumetric)
        assert tex and u.EditorAssetLibrary.save_loaded_asset(tex,False)
        u.log('BAKED '+name)

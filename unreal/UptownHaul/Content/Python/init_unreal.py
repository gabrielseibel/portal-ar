"""Runs by itself when the editor opens the project. The first time it builds all assets, later it does nothing."""
import unreal

def _first_start(delta):
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_handle)
    if not unreal.EditorAssetLibrary.does_asset_exist('/Game/Uptown/Maps/Uptown'):
        import uptown_setup
        uptown_setup.run()

_handle = unreal.register_slate_post_tick_callback(_first_start)

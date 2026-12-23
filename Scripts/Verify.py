import json
from pathlib import Path
import unreal as u

browser = u.get_editor_subsystem(u.ContentBrowserDataSubsystem)
registry = u.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous(["/Game/Falcon", "/Game/DreamSFX/Graphs"], True)
data = {
    "engine": u.SystemLibrary.get_engine_version(),
    "map": u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_name(),
    "PluginBrowser": "PluginBrowser" in u.PluginBlueprintLibrary.get_enabled_plugin_names(),
    "activeDataSources": sorted(str(x) for x in browser.get_active_data_sources()),
    "graphs": sorted(str(a.asset_name) for a in registry.get_assets_by_path("/Game/DreamSFX/Graphs")),
    "assets": sorted(str(a.asset_name) for a in registry.get_assets_by_path("/Game/Falcon"))
}
u.log("FALCON_EDITOR " + json.dumps(data))
assert data["PluginBrowser"] and "AssetData" in data["activeDataSources"]
assert data["map"] == "Valley"
assert {"MS_falcon_d" + x for x in ("slipstream", "primaries", "flock", "whitewater")} <= set(data["graphs"])
assert {"M_Atmosphere", "T_Field", "T_Inversion", "M_Fir", "M_Quill", "M_Gull", "M_Alpine", "M_Falls", "M_Sky", "M_River", "M_Granite", "Valley", "soundtrack"} <= set(data["assets"])
out = Path(u.Paths.project_saved_dir()) / "Editor.json"
out.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")

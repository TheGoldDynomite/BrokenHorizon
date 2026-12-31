"""UE 5.9. Import the four licensed Fab UE medium ZIPs into a local-only folder.

Run in the editor with First Light open and no dirty packages. See
Docs/Production/FirstLight_Fab.md. No network, overwrite or level save.
"""
from hashlib import sha256
import json
from pathlib import Path
from zipfile import ZipFile

import unreal


ROOT = "/Game/BrokenHorizon/Environment/FirstLightFab"
SOURCE = {
    "Asphalt": ("asphalt_tjmnbdmcw_2k_ue_mid.zip", "tjmnbdmcw",
                "fae958a5014e64498e6a1f0c2d237fa2422e7fb377696d7f44fe6945c1f4cf8e"),
    "Wall": ("weathered_concrete_wall_vi4idbm_2k_ue_mid.zip", "vi4idbm",
             "23b6865bc0a87bf634c5be411c72d6fabd1b9daabe6d5686dcef2d6dcd8e6c09"),
    "Barrier": ("concrete_barrier_tlirffpfa_ue_mid.zip", "tlirffpfa",
                "37334dad08dacb836188304ac5163b15e14652f1a71121a59e5933c1d899ced5"),
    "Pallet": ("wooden_pallet_vh1jeck_ue_mid.zip", "vh1jeck",
               "7ec560b46b208ff2884387bec63c68f82903f3c0c4d05721f0bf10e7af24bcd3"),
}


def require_clean_editor():
    if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
        raise RuntimeError("Stop PIE before authoring.")
    if (unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages() or
            unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()):
        raise RuntimeError("Finish or save pending editor work first.")


def import_local(downloads):
    require_clean_editor()
    lib = unreal.EditorAssetLibrary
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    folder = saved / "FirstLightFab" / "Source"
    tasks = []
    for group, (filename, code, expected) in SOURCE.items():
        dest = ROOT + "/" + group
        if lib.does_directory_exist(dest):
            raise RuntimeError("Refusing to overwrite " + dest)
        archive = Path(downloads) / filename
        if sha256(archive.read_bytes()).hexdigest() != expected:
            raise RuntimeError("Unexpected archive version. Recheck the Fab listing and contents of " + filename)
        textures = [f"Textures/T_{code}_2K_{suffix}.png" for suffix in ("B", "N", "ORM")]
        gltf = code + "_tier_2.gltf"
        model = group in ("Barrier", "Pallet")
        with ZipFile(archive) as zipped:
            for name in textures + ([gltf, code + "_tier_2.bin"] if model else []):
                path = folder / code / name
                path.parent.mkdir(exist_ok=True, parents=True)
                data = zipped.read(name)
                if path.exists():
                    if path.read_bytes() != data:
                        raise RuntimeError("Local source already modified at " + str(path))
                else:
                    path.write_bytes(data)
        for name in ([gltf] if model else textures):
            task = unreal.AssetImportTask()
            task.filename = str(folder / code / name)
            task.destination_path = dest
            task.automated = True
            task.replace_existing = False
            task.save = True
            tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    result = {}
    for group in SOURCE:
        contents = list(lib.list_assets(ROOT + "/" + group, recursive=True))
        result[group] = contents
        items = [lib.load_asset(path) for path in contents]
        if sum(isinstance(a, unreal.Texture2D) for a in items) < 3:
            raise RuntimeError("Incomplete texture set in " + group)
        if group in ("Pallet", "Barrier") and sum(isinstance(a, unreal.StaticMesh) for a in items) != 1:
            raise RuntimeError("Expected one mesh in " + group)
    (folder.parent / "Imported.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    return result


if __name__ == "__main__":
    unreal.log(str(import_local(Path.home() / "Downloads")))

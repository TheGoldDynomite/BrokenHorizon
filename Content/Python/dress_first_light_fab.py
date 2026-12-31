"""Preview and verify the local First Light dressing pass in UE 5.9.

The map stays unsaved until save_preview() is explicitly called after review.
Original actors receive surface or text material overrides only.
"""
from datetime import datetime, timezone
from hashlib import sha256
import json
from pathlib import Path
import shutil

import unreal
from import_first_light_fab import ROOT, require_clean_editor


MAP = "/Game/BrokenHorizon/Maps/L_FirstLight_Graybox"
TAG = "BH_Fab_FirstLight_01"
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FirstLightFab"
FILE = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / (MAP[6:] + ".umap")
CUBE = "/Engine/BasicShapes/Cube"
BERTH = ROOT + "/Finishes/MI_FL_Berth"
LAMP = (4400, 32, 249)
LAMP_CANDELAS = 25
FINISHES = {
    # The flat road and floor overlap at Z=7. Match material and world UVs across both.
    "M_FL_Asphalt": ["ApproachRoad", "AdminFloor", "CompoundRoad", "CompoundFloor"],
    "M_FL_Wall": ["AdminSouthWall", "AdminNorthWall", "AdminEastWall", "AdminInteriorWall",
                  "AdminFrontWallSouth", "AdminFrontWallNorth", "NorthBoundaryWall",
                  "SouthBoundaryWall", "RoadBarrier", "SecurityWallSouth", "SecurityWallNorth",
                  "CompoundSouthWall", "CompoundNorthWall", "CompoundEastWall",
                  "CommsInteriorSouth", "CommsInteriorNorth", "ExtractionBoundaryNorth",
                  "ExtractionBoundarySouth"],
    "MI_FL_Apron": ["Ground", "ExtractionPad"],
    "MI_FL_Olive": ["StartShelterSouth", "StartShelterNorth", "StartShelterRear",
                    "ApproachCover_01", "ApproachCover_02", "ApproachCover_04",
                    "SecurityCheckpointCoverNorth", "SecurityCheckpointCoverSouth",
                    "CompoundCoverNorth", "CompoundCoverSouth", "AdminDesk"],
    "MI_FL_Slate": ["ApproachCover_00", "ApproachCover_03", "StartCover", "AdminCover",
                    "CommsConsoleCoverSouth", "CommsConsoleCoverNorth",
                    "ExtractionCoverSouth", "ExtractionCoverNorth"],
}
MATERIALS = {"FL_" + label: ROOT + "/Finishes/" + mat for mat, labels in FINISHES.items() for label in labels}
BARRIER = ROOT + "/Barrier/tlirffpfa_tier_2/StaticMeshes/tlirffpfa_tier_2"
PALLET = ROOT + "/Pallet/vh1jeck_tier_2/StaticMeshes/vh1jeck_tier_2"
SCENE = ROOT + "/Scenery/SM_FL_{0}/StaticMeshes/SM_FL_{0}"
# Centimetres. Each model rests against an existing blocker. Leave the lane and door clear.
PROPS = {
    "GuardL": (BARRIER, (1510, -81, 7), 0, 0),
    "GuardR": (BARRIER, (1790, 81, 7), 180, 0),
    "AdminL": (BARRIER, (2112, -390, 0), 90, 0),
    "AdminR": (BARRIER, (2112, 390, 0), -90, 0),
    "Freight": (PALLET, (905, 559, 60), 180, 90),
    "Stores": (PALLET, (1405, -539, 60), 0, 90),
    "Hardware": (SCENE.format("Hardware"), (0, 0, 0), 0, 0),
    "Ridge": (SCENE.format("Ridge"), (0, 0, 0), 0, 0),
    "SecurityL": (BARRIER, (4190, -595, 0), 90, 0),
    "SecurityR": (BARRIER, (4190, 595, 0), -90, 0),
    "RallyL": (BARRIER, (7990, -641, 7), 0, 0),
    "RallyR": (BARRIER, (7990, 641, 7), 180, 0),
}


def check(ok, reason):
    if not ok:
        raise RuntimeError(reason)


def editor():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    check(world.get_path_name().split(".")[0] == MAP, "Open " + MAP)
    check(not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(), "Stop PIE")
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def actors():
    return list(editor().get_all_level_actors())


def details(actor):
    data = {
        "class": actor.get_class().get_path_name(), "label": actor.get_actor_label(),
        "pose": actor.get_actor_transform().export_text(), "collision": actor.get_actor_enable_collision(),
        "tags": [str(tag) for tag in actor.tags],
    }
    if isinstance(actor, unreal.StaticMeshActor):
        c = actor.static_mesh_component
        data.update(mesh=c.static_mesh.get_path_name() if c.static_mesh else "",
                    profile=str(c.get_collision_profile_name()), channels=str(c.get_collision_enabled()),
                    navigation=c.get_editor_property("can_ever_affect_navigation"))
        if actor.get_actor_label() not in MATERIALS:
            data["materials"] = [m.get_path_name() if m else None for m in c.get_materials()]
    return data


def original():
    return {a.get_editor_property("actor_guid").export_text(): details(a)
            for a in actors() if not a.actor_has_tag(TAG)}


def package(asset):
    return asset.get_path_name().split(".")[0] if asset else ""


def assets():
    paths = set(MATERIALS.values()) | {entry[0] for entry in PROPS.values()} | {BERTH}
    result = {path: unreal.load_asset(path) for path in paths}
    for path, obj in result.items():
        check(obj and package(obj) == path, "Missing " + path)
        if isinstance(obj, unreal.Material):
            check(not unreal.MaterialEditingLibrary.get_material_error_expressions(obj), "Shader error on " + path)
    return result


def target_actors():
    table = {a.get_actor_label(): a for a in actors() if a.get_actor_label() in MATERIALS}
    check(len(table) == len(MATERIALS), "Some original lane actors are missing")
    for label, actor in table.items():
        check(actor.actor_has_tag("BH_Auto_FirstLight") and isinstance(actor, unreal.StaticMeshActor)
              and package(actor.static_mesh_component.static_mesh) == CUBE, "Unexpected target " + label)
    return table


def berth():
    matches = [a for a in actors() if a.get_actor_label() == "FirstLightResupplyB"]
    check(len(matches) == 1 and matches[0].get_class().get_name() == "BHOperationSiteMarker",
          "Expected the Resupply B berth marker")
    return matches[0].get_component_by_class(unreal.TextRenderComponent)


def return_light():
    actor = editor().spawn_actor_from_class(unreal.PointLight, unreal.Vector(*LAMP))
    actor.set_actor_label("FL_Fab_ReturnLight")
    actor.set_folder_path("First Light/Local Fab")
    actor.set_actor_enable_collision(False)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    light = actor.get_component_by_class(unreal.PointLightComponent)
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_cast_shadows(False)
    light.set_light_color(unreal.LinearColor(.81, .9, 1))
    light.set_intensity_units(unreal.LightUnits.CANDELAS)
    light.set_intensity(LAMP_CANDELAS)
    light.set_source_radius(24)
    light.set_attenuation_radius(495)


def place(name, spec, loaded):
    path, location, yaw, roll = spec
    actor = editor().spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location),
                                           unreal.Rotator(roll=roll, yaw=yaw, pitch=0))
    actor.set_actor_label("FL_Fab_" + name)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    actor.set_folder_path("First Light/Local Fab")
    actor.set_actor_enable_collision(False)
    comp = actor.static_mesh_component
    comp.set_editor_property("can_ever_affect_navigation", False)
    comp.set_collision_profile_name("NoCollision")
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_editor_property("generate_overlap_events", False)
    comp.set_static_mesh(loaded[path])
    if name == "Ridge":
        comp.set_cast_shadow(False)
    comp.set_mobility(unreal.ComponentMobility.STATIC)


def inspect(folder):
    folder = Path(folder)
    before = json.loads((folder / "before.json").read_text(encoding="utf-8"))
    baseline = before["actors"]
    current = original()
    check(current == baseline, "An original actor changed beyond its intended material override")
    loaded = assets()
    for label, actor in target_actors().items():
        check(actor.static_mesh_component.get_material(0) == loaded[MATERIALS[label]], "Finish mismatch " + label)
    placed = {a.get_actor_label(): a for a in actors() if a.actor_has_tag(TAG)}
    check(len(placed) == len(PROPS)+1 and len(actors()) == len(baseline) + len(placed), "Dressing count mismatch")
    check(berth().get_material(0) == loaded[BERTH], "Berth label mismatch")
    actor = placed["FL_Fab_ReturnLight"]
    light = actor.get_component_by_class(unreal.PointLightComponent)
    check((actor.get_actor_location() - unreal.Vector(*LAMP)).length() < .1
          and not actor.get_actor_enable_collision() and not light.get_editor_property("cast_shadows")
          and not light.get_editor_property("can_ever_affect_navigation")
          and light.get_editor_property("intensity_units") == unreal.LightUnits.CANDELAS
          and abs(light.get_editor_property("intensity") - LAMP_CANDELAS) < .1, "Invalid return light")
    for name, (path, location, yaw, roll) in PROPS.items():
        actor = placed["FL_Fab_" + name]
        comp = actor.static_mesh_component
        check(comp.static_mesh == loaded[path] and not actor.get_actor_enable_collision()
              and comp.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION
              and not comp.get_editor_property("can_ever_affect_navigation")
              and not comp.get_editor_property("generate_overlap_events"), "Invalid prop " + name)
        expected = unreal.Rotator(yaw=yaw, roll=roll, pitch=0)
        check((actor.get_actor_location() - unreal.Vector(*location)).length() < 0.1
              and (actor.get_actor_scale3d() - unreal.Vector(1, 1, 1)).length() < .001
              and actor.get_actor_rotation().is_near_equal(expected, .1), "Unexpected transform for " + name)
    return {"original": len(current), "finishes": len(MATERIALS), "decorations": len(placed),
            "text_materials": 1, "lights": 1,
            "map": MAP, "backup": str(folder), "priorHash": before["sha256"]}


def preview():
    require_clean_editor()
    check(not any(a.actor_has_tag(TAG) for a in actors()), "Already dressed. Use inspect() instead.")
    loaded = assets()
    table = target_actors()
    text = berth()
    check(package(text.get_material(0)) == "/Engine/EngineMaterials/DefaultTextMaterialOpaque",
          "Preserving custom berth text")
    for label, actor in table.items():
        check(package(actor.static_mesh_component.get_material(0)) == "/Engine/EngineMaterials/WorldGridMaterial",
              "Preserving custom material on " + label)
    folder = SAVED / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    folder.mkdir(parents=True, exist_ok=False)
    copy = Path(shutil.copy2(FILE, folder / FILE.name))
    digest = sha256(copy.read_bytes()).hexdigest()
    check(sha256(FILE.read_bytes()).hexdigest() == digest, "Backup verification failed")
    baseline = original()
    check(len(baseline) == len(actors()), "Actor GUID collision")
    (folder / "before.json").write_text(json.dumps({"sha256": digest, "actors": baseline}, indent=2),
                                        encoding="utf-8")
    with unreal.ScopedEditorTransaction("Dress First Light from local Fab content"):
        text.modify()
        text.set_text_material(loaded[BERTH])
        return_light()
        for label, actor in table.items():
            actor.static_mesh_component.modify()
            actor.static_mesh_component.set_material(0, loaded[MATERIALS[label]])
        for name, spec in PROPS.items():
            place(name, spec, loaded)
    unreal.log("First Light unsaved preview, backup " + str(folder))
    return inspect(folder)


def save_preview(folder):
    report = inspect(folder)
    check(sha256(FILE.read_bytes()).hexdigest() == report["priorHash"], "Map changed on disk")
    check(not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
          and [x.get_name() for x in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()] == [MAP],
          "Expected only the First Light level to be dirty")
    check(unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level(), "Map save failed")
    report["savedHash"] = sha256(FILE.read_bytes()).hexdigest()
    check(report["savedHash"] != report["priorHash"], "No saved map change")
    (Path(folder) / "saved.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


if __name__ == "__main__":
    unreal.log(str(preview()))

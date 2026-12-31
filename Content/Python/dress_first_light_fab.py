"""Preview and verify the local First Light dressing pass in UE 5.9.

The map stays unsaved until save_preview() is explicitly called after review.
Original actors receive material overrides and two lighting adjustments.
"""
from datetime import datetime, timezone
from hashlib import sha256
import json
from pathlib import Path
import shutil

import unreal
import first_light_comms as comms
import first_light_cover as cover
import first_light_scenery as scenery
import first_light_uniforms as uniforms
from import_first_light_fab import ROOT, require_clean_editor


MAP = "/Game/BrokenHorizon/Maps/L_FirstLight_Graybox"
TAG = "BH_Fab_FirstLight_01"
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FirstLightFab"
FILE = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / (MAP[6:] + ".umap")
CUBE = "/Engine/BasicShapes/Cube"
RIVER = ROOT + "/Finishes/MI_FL_River"
GLASS = ROOT + "/Finishes/MI_FL_Glass"
SHORE = "FirstLightWaterShoreEast"
OLD_SHORE = "/Game/BrokenHorizon/Environment/Materials/M_BH_Terrain_Prototype"
BULB = (1, .39, .117)
PRACTICALS = {
    "Vault": ((80, 120, 268), 5.5, 455, (.82, .9, 1)),
    "LeftSconce": ((2073, -240, 231), 7, 321, BULB),
    "RightSconce": ((2073, 240, 231), 7, 321, BULB),
    "SouthTurn": ((4838, -949, 223), 4, 286, BULB),
    "NorthTurn": ((4838, 949, 223), 4, 286, BULB),
    "SouthExit": ((7275, -952, 229), 5, 302, BULB),
    "NorthExit": ((7275, 952, 229), 5, 302, BULB),
}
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
    "MI_FL_Apron": ["ExtractionPad"],
    "MI_FL_ServiceRoad": ["Ground"],
    "MI_FL_FieldCloth": ["StartCover"],
    "MI_FL_CoatedMetal": ["StartShelterSouth", "StartShelterNorth", "StartShelterRear"],
    "MI_FL_Olive": ["ApproachCover_01", "ApproachCover_02", "ApproachCover_04",
                    "SecurityCheckpointCoverNorth", "SecurityCheckpointCoverSouth",
                    "CompoundCoverNorth", "CompoundCoverSouth", "AdminDesk"],
    "MI_FL_Slate": ["ApproachCover_00", "ApproachCover_03", "AdminCover",
                    "CommsConsoleCoverSouth", "CommsConsoleCoverNorth",
                    "ExtractionCoverSouth", "ExtractionCoverNorth"],
}
MATERIALS = {"FL_" + label: ROOT + "/Finishes/" + mat for mat, labels in FINISHES.items() for label in labels}
# Render a fitted replica while keeping the original mesh available to physics and navigation.
COVERS = {f"FL_ApproachCover_0{i}": "Freight_" + str(i) for i in range(5)}
COVERS.update({"FL_AdminCover": "OfficeStorage", "FL_ExtractionCoverSouth": "Supply_-1",
               "FL_ExtractionCoverNorth": "Supply_1"})
# Reuse the local level's finishes on corresponding transient shelter components.
GATE = {"FL_SecurityCheckpointCoverNorth": 1, "FL_SecurityCheckpointCoverSouth": -1}
PALETTE = {"FL_StartCover": "BH_FL_Cloth", "FL_StartShelterRear": "BH_FL_Metal"}
BARRIER = ROOT + "/Barrier/tlirffpfa_tier_2/StaticMeshes/tlirffpfa_tier_2"
PALLET = ROOT + "/Pallet/vh1jeck_tier_2/StaticMeshes/vh1jeck_tier_2"

# Centimetres. Each model rests against an existing blocker. Leave the lane and door clear.
LEGACY_PROPS = {
    "GuardL": (BARRIER, (1510, -81, 7), 0, 0),
    "GuardR": (BARRIER, (1790, 81, 7), 180, 0),
    "AdminL": (BARRIER, (2112, -390, 0), 90, 0),
    "AdminR": (BARRIER, (2112, 390, 0), -90, 0),
    "Freight": (PALLET, (905, 559, 60), 180, 90),
    "Stores": (PALLET, (1405, -539, 60), 0, 90),
    "SecurityL": (BARRIER, (4190, -595, 0), 90, 0),
    "SecurityR": (BARRIER, (4190, 595, 0), -90, 0),
    "RallyL": (BARRIER, (7990, -641, 7), 0, 0),
    "RallyR": (BARRIER, (7990, 641, 7), 180, 0),
    **scenery.layout(),
}
PROPS = {**LEGACY_PROPS, **comms.layout(PALLET)}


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
        if actor.get_actor_label() not in MATERIALS and actor.get_actor_label() != SHORE:
            data["materials"] = [m.get_path_name() if m else None for m in c.get_materials()]
    return data


def original():
    return {a.get_editor_property("actor_guid").export_text(): details(a)
            for a in actors() if not a.actor_has_tag(TAG)}


def package(asset):
    return asset.get_path_name().split(".")[0] if asset else ""


def assets():
    paths = set(MATERIALS.values()) | {entry[0] for entry in PROPS.values()} | {BERTH, scenery.CLOUD, RIVER, GLASS}
    paths.update((uniforms.UNIFORM, uniforms.RIFLE, uniforms.PARTNER))
    paths.update(uniforms.equipment.check_models())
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


def route_labels():
    markers = [a for a in actors() if a.get_actor_label() in ("FirstLightResupplyA", "FirstLightResupplyB")]
    check(len(markers) == 2 and len({m.get_actor_label() for m in markers}) == 2
          and all(m.get_class().get_name() == "BHOperationSiteMarker" for m in markers),
          "Check the convoy and berth markers")
    return [m.get_component_by_class(unreal.TextRenderComponent) for m in markers]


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


def overcast(loaded):
    actor = editor().spawn_actor_from_class(unreal.VolumetricCloud, unreal.Vector(0, 0, 0))
    actor.set_actor_label("FL_Fab_Cloud")
    actor.set_actor_enable_collision(False)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    actor.set_folder_path("First Light/Local Fab")
    layer = actor.get_component_by_class(unreal.VolumetricCloudComponent)
    layer.set_material(loaded[scenery.CLOUD])
    layer.set_layer_bottom_altitude(.66)
    layer.set_layer_height(7)
    layer.set_view_sample_count_scale(.65)
    scenery.tune_lights({a.get_actor_label(): a for a in actors()})
    color = editor().spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, -300))
    color.set_actor_label("FL_Fab_Grade")
    color.set_actor_enable_collision(False)
    color.set_editor_property("tags", [unreal.Name(TAG)])
    color.set_folder_path("First Light/Local Fab")
    scenery.grade(color)


def find_route():
    # Preserve the original map's records. During play BHWaterSurface uses
    # one river east of the dry approach. A fresh setup already has that shape.
    route = [a for a in actors() if a.get_class().get_name() == "BHWaterSurface"
             and str(a.get_editor_property("water_id")) == "FirstLightWaterRoute01"]
    check(route, "The First Light water route is missing")
    for actor in route:
        location = actor.get_actor_location()
        extents = actor.get_editor_property("surface_extents")
        check(actor.actor_has_tag("BH_Auto_FirstLight_Water")
              and any((location - unreal.Vector(x, 300, 0)).length() < .1 and
                      (extents - unreal.Vector(half, 900, 120)).length() < .1
                      for x, half in ((8500, 4200), (10700, 2000)))
              and actor.get_editor_property("surface_height") == 0
              and actor.get_actor_rotation().is_near_equal(unreal.Rotator(), .1)
              and (actor.get_actor_scale3d() - unreal.Vector(1, 1, 1)).length() < .001,
              "Unexpected water geometry on " + actor.get_name())
    return sorted(route, key=lambda a: a.get_editor_property("actor_guid").export_text())


def crossing(loaded, apply):
    route = find_route()
    for index, actor in enumerate(route):
        label = actor.get_component_by_class(unreal.TextRenderComponent)
        surface = actor.get_component_by_class(unreal.StaticMeshComponent)
        check(surface and label and surface.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION,
              "Unexpected water components")
        if apply:
            label.modify()
            label.set_hidden_in_game(True)
            surface.modify()
            surface.set_hidden_in_game(index != 0)
            if index == 0:
                surface.set_material(0, loaded[RIVER])
        check(label.get_editor_property("hidden_in_game")
              and surface.get_editor_property("hidden_in_game") == (index != 0)
              and (index != 0 or surface.get_material(0) == loaded[RIVER]), "Water presentation mismatch")
    shore = [a for a in actors() if a.get_actor_label() == SHORE]
    check(len(shore) == 1 and shore[0].actor_has_tag("BH_Auto_FirstLight_Shoreline")
          and package(shore[0].static_mesh_component.static_mesh) == CUBE, "Missing landing")
    end = shore[0].static_mesh_component
    if apply:
        check(package(end.get_material(0)) in (OLD_SHORE, MATERIALS["FL_Ground"]), "Custom landing material")
        end.modify()
        end.set_material(0, loaded[MATERIALS["FL_Ground"]])
    check(end.get_material(0) == loaded[MATERIALS["FL_Ground"]], "Landing finish mismatch")
    return len(route)


def practical(name, spec):
    location, candelas, radius, color = spec
    actor = editor().spawn_actor_from_class(unreal.PointLight, unreal.Vector(*location))
    actor.set_actor_label("FL_Fab_" + name)
    actor.set_folder_path("First Light/Local Fab")
    actor.set_actor_enable_collision(False)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    light = actor.get_component_by_class(unreal.PointLightComponent)
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_cast_shadows(False)
    light.set_light_color(unreal.LinearColor(*color))
    light.set_intensity_units(unreal.LightUnits.CANDELAS)
    light.set_intensity(candelas)
    light.set_source_radius(65 if name == "Vault" else 12)
    light.set_attenuation_radius(radius)


def dimensions(spec):
    return (*spec, (1, 1, 1), 0) if len(spec) == 4 else spec


def place(name, spec, loaded):
    path, location, yaw, roll, scale, pitch = dimensions(spec)
    actor = editor().spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location),
                                           unreal.Rotator(roll=roll, yaw=yaw, pitch=pitch))
    actor.set_actor_scale3d(unreal.Vector(*scale))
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
    if path == scenery.WINDOW:
        comp.set_material(0, loaded[GLASS])
    comp.set_cast_shadow(scenery.use_shadows(name, path))
    comp.set_mobility(unreal.ComponentMobility.STATIC)
    cover.configure(name, actor)


def finish(label, actor, loaded):
    comp = actor.static_mesh_component
    comp.modify()
    comp.set_material(0, loaded[MATERIALS[label]])
    if label in PALETTE:
        current = list(comp.get_editor_property("component_tags"))
        if PALETTE[label] not in map(str, current):
            comp.set_editor_property("component_tags", current + [unreal.Name(PALETTE[label])])
    if label in COVERS or label in GATE or label in comms.GROUPS:
        comp.set_hidden_in_game(True)


def trim(loaded, apply):
    targets = {
        "FL_LockedSecurityDoor": {"DoorMesh": ("M_BH_Military", "M_BH_Roof")},
        "FirstLight Armored Threat": {p: ("M_BH_Military",) for p in ("ThreatMesh", "BarrelMesh", "TurretMesh")},
    }
    metal = loaded[MATERIALS["FL_StartShelterRear"]]
    for label, selected in targets.items():
        matches = [a for a in actors() if a.get_actor_label() == label]
        check(len(matches) == 1, "Check " + label)
        parts = {c.get_name(): c for c in matches[0].get_components_by_class(unreal.StaticMeshComponent)}
        for name, slots in selected.items():
            part = parts[name]
            for index, previous in enumerate(slots):
                expected = metal if index == 0 else loaded[MATERIALS["FL_StartCover"]]
                if apply:
                    prior = part.get_material(index)
                    check(prior == expected or prior.get_name() == previous, "Unexpected finish on " + name)
                    part.modify()
                    part.set_material(index, expected)
                check(part.get_material(index) == expected, "Material mismatch " + name)


def inspect(folder, *, legacy_cover=False, legacy_comms=False):
    props = LEGACY_PROPS if legacy_comms else PROPS
    folder = Path(folder)
    before = json.loads((folder / "before.json").read_text(encoding="utf-8"))
    baseline = before["actors"]
    # The original version of the inspection recorded the landing's prototype material.
    for data in baseline.values():
        if data["label"] == SHORE and "materials" in data:
            check(data.pop("materials") == [OLD_SHORE + ".M_BH_Terrain_Prototype"], "Custom landing snapshot")
    current = original()
    check(current == baseline, "An original actor changed beyond its intended material override")
    loaded = assets()
    for label, actor in target_actors().items():
        check(actor.static_mesh_component.get_material(0) == loaded[MATERIALS[label]], "Finish mismatch " + label)
    placed = {a.get_actor_label(): a for a in actors() if a.actor_has_tag(TAG)}
    # The optional river pass is applied after the equipment and cover checks.
    import first_light_landing as landing
    bank_scans = landing.banks()
    if any("FL_Fab_" + key in placed for key in bank_scans):
        props = {**props, **bank_scans, **landing.foreshore()}
        for path in {spec[0] for spec in bank_scans.values()}:
            loaded[path] = unreal.load_asset(path)
            check(loaded[path], "Missing shoreline mesh " + path)
    else:
        bank_scans = {}
    check(len(placed) == len(props) + len(PRACTICALS) + 3 and len(actors()) == len(baseline) + len(placed),
          "Dressing count mismatch")
    if not legacy_cover:
        cover.check_hulls(placed)
    routes = crossing(loaded, False)
    for name, (location, candelas, radius, _) in PRACTICALS.items():
        point = placed["FL_Fab_" + name]
        bulb = point.get_component_by_class(unreal.PointLightComponent)
        check(not point.get_actor_enable_collision() and not bulb.get_editor_property("cast_shadows")
              and (point.get_actor_location() - unreal.Vector(*location)).length() < .1
              and abs(bulb.get_editor_property("intensity") - candelas) < .01
              and abs(bulb.get_editor_property("attenuation_radius") - radius) < .1, "Light mismatch " + name)
    labels = route_labels()
    check(all(c.get_material(0) == loaded[BERTH] for c in labels), "Convoy or berth label mismatch")
    uniforms.partner(actors(), loaded, False)
    actor = placed["FL_Fab_ReturnLight"]
    light = actor.get_component_by_class(unreal.PointLightComponent)
    check((actor.get_actor_location() - unreal.Vector(*LAMP)).length() < .1
          and not actor.get_actor_enable_collision() and not light.get_editor_property("cast_shadows")
          and not light.get_editor_property("can_ever_affect_navigation")
          and light.get_editor_property("intensity_units") == unreal.LightUnits.CANDELAS
          and abs(light.get_editor_property("intensity") - LAMP_CANDELAS) < .1, "Invalid return light")
    by_label = {a.get_actor_label(): a for a in actors()}
    for label, name in COVERS.items():
        base = by_label[label]
        check(base.static_mesh_component.get_editor_property("hidden_in_game"), "Exposed block " + label)
        skin = placed["FL_Fab_" + name]
        center, radius = skin.get_actor_bounds(False)
        expected_center, expected_radius = base.get_actor_bounds(False)
        check((center - expected_center).length() < 11 and (radius - expected_radius).length() < 12,
              "Cover differs from original collision envelope " + label)
    for label, side in GATE.items():
        base = by_label[label]
        check(base.static_mesh_component.get_editor_property("hidden_in_game"), "Exposed block " + label)
        center, radius = base.get_actor_bounds(False)
        extents = [placed[f"FL_Fab_Revetment_{side}_{face}_{row}"].get_actor_bounds(False)
                   for face in (-1, 1) for row in range(4)]
        for axis in ("x", "y", "z"):
            for sign in (-1, 1):
                edge = max(sign * getattr(p - center, axis) + getattr(r, axis) for p, r in extents)
                check(abs(edge - getattr(radius, axis)) < 12, "Sandbag fit " + label)
    trim(loaded, False)
    guards = uniforms.guard_list(actors())
    for guard in guards:
        uniforms.inspect(guard, loaded)
    for label, tag in PALETTE.items():
        check(by_label[label].static_mesh_component.component_has_tag(tag), "Missing finish " + label)
    grade = placed["FL_Fab_Grade"]
    check(grade.get_editor_property("unbound") and not grade.get_actor_enable_collision(), "Unexpected grading")
    cloud = placed["FL_Fab_Cloud"].get_component_by_class(unreal.VolumetricCloudComponent)
    check(cloud.get_editor_property("material") == loaded[scenery.CLOUD], "Cloud material changed")
    sun = by_label["FL_DirectionalLight"].get_component_by_class(unreal.DirectionalLightComponent)
    sky = by_label["FL_SkyLight"].get_component_by_class(unreal.SkyLightComponent)
    check(abs(sun.get_editor_property("intensity") - scenery.SUN) < .01
          and abs(sun.get_editor_property("light_source_angle") - scenery.SUN_ANGLE) < .01
          and sky.get_editor_property("real_time_capture")
          and abs(sky.get_editor_property("intensity") - scenery.SKY) < .01, "Unexpected outdoor lighting")
    store_refs = 0 if legacy_comms else comms.inspect(by_label, placed)
    for name, spec in props.items():
        path, location, yaw, roll, scale, pitch = dimensions(spec)
        actor = placed["FL_Fab_" + name]
        comp = actor.static_mesh_component
        check(comp.static_mesh == loaded[path] and cover.matches(name, actor, legacy_cover)
              and (path != scenery.WINDOW or comp.get_material(0) == loaded[GLASS])
              and comp.get_editor_property("cast_shadow") == scenery.use_shadows(name, path),
              "Invalid prop " + name)
        expected = unreal.Rotator(yaw=yaw, roll=roll, pitch=pitch)
        check((actor.get_actor_location() - unreal.Vector(*location)).length() < 0.1
              and (actor.get_actor_scale3d() - unreal.Vector(*scale)).length() < .001
              and actor.get_actor_rotation().quaternion().angular_distance(expected.quaternion()) < .002, "Unexpected transform for " + name)
    return {"original": len(current), "finishes": len(MATERIALS), "decorations": len(placed),
            "bank_scans": len(bank_scans),
            "text_materials": len(labels), "lights": 1 + len(PRACTICALS), "water_volumes": routes,
            "retuned_lights": 2, "clouds": 1, "partner_outfit": 1, "player_rifle": 1,
            "cover_skins": len(COVERS) + len(GATE) + (0 if legacy_comms else len(comms.GROUPS)),
            "store_refs": store_refs, "uniforms": len(guards), "postprocess": 1,
            "ground_cover": 0 if legacy_cover else len(cover.GROUND),
            "trace_cover": 0 if legacy_cover else len(cover.TOP),
            "map": MAP, "backup": str(folder), "priorHash": before["sha256"]}


def preview():
    require_clean_editor()
    check(not any(a.actor_has_tag(TAG) for a in actors()), "Already dressed. Use inspect() instead.")
    loaded = assets()
    comms.stores.models()
    table = target_actors()
    guards = uniforms.guard_list(actors())
    labels = route_labels()
    check(all(package(c.get_material(0)) == "/Engine/EngineMaterials/DefaultTextMaterialOpaque" for c in labels),
          "Preserving custom route text")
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
        for text in labels:
            text.modify()
            text.set_text_material(loaded[BERTH])
        uniforms.partner(actors(), loaded, True)
        comms.stores.kit(apply=True)
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        comms.stores.restore_first_light_defaults(world, True)
        return_light()
        crossing(loaded, True)
        trim(loaded, True)
        for guard in guards:
            uniforms.equip(guard, loaded)
        for name, spec in PRACTICALS.items():
            practical(name, spec)
        overcast(loaded)
        for label, actor in table.items():
            finish(label, actor, loaded)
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

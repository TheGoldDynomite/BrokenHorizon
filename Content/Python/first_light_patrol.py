"""Prepare the licensed First Light patrol vehicle in UE 5.9.

The publisher exports the body as a static mesh named interior and all
moving panels as a skeletal mesh. The parked version uses their original
bind pose. No files in the publisher folders are edited.
"""
from datetime import datetime, timezone
from hashlib import sha256
import json
from pathlib import Path
import shutil

import unreal as ue

import dress_first_light_fab as level
import first_light_drops as drops
import first_light_stores as stores
from import_first_light_fab import require_clean_editor

PACK = ("/Game/Fab/Tactical_4x4_APC_Armored_Military_Vehicle_3D_PBR__Game_Ready_/"
        "tactical_4x4_apc_armored_military_vehicle_pbr/")
BODY = PACK + "StaticMeshes/interior"
DOORS = PACK + "SkeletalMeshes/DoorRearHatch"
GUN = "/Game/Fab/Fixed_Machine_Gun__Turret_/MG_turret_portable"
PARKED = stores.DIR + "SM_FL_PatrolVehicle"
THREAT = "FirstLightArmoredThreat01"
LIB = ue.EditorAssetLibrary


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def _source():
    body, doors, gun = (ue.load_asset(path) for path in (BODY, DOORS, GUN))
    check(isinstance(body, ue.StaticMesh) and isinstance(doors, ue.SkeletalMesh)
          and isinstance(gun, ue.StaticMesh), "Check the two Fab imports")
    check(body.get_num_triangles(0) == 32955 and gun.get_num_triangles(0) == 4267,
          "Check the source geometry before fitting a new revision")
    return body, doors, gun


def _validate(mesh, materials):
    check(isinstance(mesh, ue.StaticMesh), "Expected a static patrol vehicle")
    # The exported light switches use zero-scale joints in the closed pose.
    # UE drops collapsed faces when compiling the render data.
    source, outcome = ue.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
        mesh, ue.DynamicMesh(), ue.GeometryScriptCopyMeshFromAssetOptions(), ue.GeometryScriptMeshReadLOD())
    check(outcome == ue.GeometryScriptOutcomePins.SUCCESS and source.get_triangle_count() == 38613 and
          mesh.get_num_triangles(0) == 38335, "Check the closed vehicle against the original parts")
    assigned = [s.material_interface for s in mesh.get_editor_property("static_materials")]
    check(assigned == list(materials), "Unexpected patrol materials. Preserve the local mesh for inspection")
    return mesh.get_path_name()


def prepare():
    """Combine only the supplied meshes, preserving the material IDs and shared pivot."""
    require_clean_editor()
    body, doors, _ = _source()
    api = ue.GeometryScript_AssetUtils
    options = ue.GeometryScriptCopyMeshFromAssetOptions()
    lod = ue.GeometryScriptMeshReadLOD()
    hull, status = api.copy_mesh_from_static_mesh(body, ue.DynamicMesh(), options, lod)
    check(status == ue.GeometryScriptOutcomePins.SUCCESS, "Body extraction failed")
    panels, status = api.copy_mesh_from_skeletal_mesh(doors, ue.DynamicMesh(), options, lod)
    check(status == ue.GeometryScriptOutcomePins.SUCCESS and panels.get_triangle_count() == 5658,
          "Unexpected door assembly")
    outer, _, _, status = api.get_section_material_list_from_static_mesh(body, lod)
    inner = [s.material_interface for s in doors.get_editor_property("materials")]
    check(status == ue.GeometryScriptOutcomePins.SUCCESS and len(outer) == 7 and len(inner) == 4,
          "Check body and door material slots")
    _, combined = hull.append_mesh_with_materials(outer, panels, inner, ue.Transform())
    check(len(combined) == 8 and all(combined) and hull.get_triangle_count() == 38613,
          "Unexpected combined model")
    if LIB.does_asset_exist(PARKED):
        if LIB.does_asset_exist(MOUNT):
            return models()[0].get_path_name()
        return _validate(ue.load_asset(PARKED), combined)
    config = ue.GeometryScriptCreateNewStaticMeshAssetOptions()
    config.set_editor_property("enable_collision", False)
    config.set_editor_property("enable_recompute_tangents", True)
    vehicle, status = ue.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(hull, PARKED, config)
    check(status == ue.GeometryScriptOutcomePins.SUCCESS and vehicle, "Could not create parked copy")
    vehicle.modify()
    vehicle.set_editor_property("static_materials", [
        ue.StaticMaterial(material_interface=mat, material_slot_name=mat.get_name()) for mat in combined])
    _validate(vehicle, combined)
    stores.gear.store(vehicle)
    return vehicle.get_path_name()


# These slots share exactly the same image indices in the publisher's GLB.
SOURCES = {"body_paint": "body_primary", "wheel_7_paint": "wheel_7_primary", "lights": "glass"}
PAINT = (.093, .112, .073, 1)
PALETTE = {"body_paint": PAINT, "wheel_7_paint": (.17, .185, .16, 1)}
MOUNT = stores.DIR + "SM_FL_PatrolMount"
FINISH = stores.DIR + "M_FL_PatrolMount"
MOUNT_MAPS = {"AlbedoTransparency": "COLOR", "Normal": "NORMAL", "MetallicSmoothness": "MASKS"}
EDIT = ue.MaterialEditingLibrary


def _local(material):
    return stores.DIR + "MI_FL_Patrol_" + material.get_name()


def _copy(path, target):
    check(not LIB.does_asset_exist(target), "Preserving " + target)
    result = LIB.duplicate_asset(path, target)
    check(result, "Failed to copy " + path)
    return result


def _limited(source, name, cap, masks=False):
    result = _copy(level.package(source), stores.DIR + "T_FL_Patrol_" + name)
    result.set_editor_property("max_texture_size", cap)
    if masks:
        result.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
        result.set_editor_property("srgb", False)
    stores.gear.store(result)
    return result


def _mount_material(prefix, finish, label):
    # The imported FBX uses one slot named arma. Its source map stores
    # metalness in RGB and smoothness in alpha. UE expects roughness.
    check(not LIB.does_asset_exist(finish), "Preserving existing mount finish")
    mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        finish.rsplit("/", 1)[1], stores.DIR.rstrip("/"), ue.Material, ue.MaterialFactoryNew())
    check(mat, "Could not create patrol mount material")
    pins = ue.MaterialProperty
    nodes = []
    for i, (name, sampler) in enumerate(MOUNT_MAPS.items()):
        original = ue.load_asset(GUN.rsplit("/", 1)[0] + "/" + prefix + name)
        check(isinstance(original, ue.Texture2D), "Check turret import " + name)
        tex = _limited(original, label + name, 1024, sampler == "MASKS")
        node = EDIT.create_material_expression(mat, ue.MaterialExpressionTextureSample, -690, 280 * i - 310)
        node.set_editor_property("texture", tex)
        node.set_editor_property("sampler_type", getattr(ue.MaterialSamplerType, "SAMPLERTYPE_" + sampler))
        nodes.append(node)
    inverse = EDIT.create_material_expression(mat, ue.MaterialExpressionOneMinus, -320, 340)
    check(EDIT.connect_material_property(nodes[0], "RGB", pins.MP_BASE_COLOR) and
          EDIT.connect_material_property(nodes[1], "RGB", pins.MP_NORMAL) and
          EDIT.connect_material_property(nodes[2], "R", pins.MP_METALLIC) and
          EDIT.connect_material_expressions(nodes[2], "A", inverse, "") and
          EDIT.connect_material_property(inverse, "", pins.MP_ROUGHNESS), "Check the turret material pins")
    EDIT.recompile_material(mat)
    check(not EDIT.get_material_error_expressions(mat), "Check the turret shader")
    stores.gear.store(mat)
    return mat


def _bindings(mats):
    return {m.get_name(): {str(v.parameter_info.name): v.parameter_value for v in
                            m.get_editor_property("texture_parameter_values")} for m in mats}


def _palette(body, originals):
    inputs = _bindings(originals)
    shared = {}
    for name, maps in inputs.items():
        if name in SOURCES:
            check(inputs[SOURCES[name]].keys() == maps.keys(), "Map slots changed on " + name)
            continue
        cap = 2048 if name == "body_primary" else 512 if name == "Int_display" else 1024
        for key, tex in maps.items():
            shared[name, key] = _limited(tex, name + "_" + key, cap)
    check(len(shared) == 16, "Check the source image count")
    for i, original in enumerate(originals):
        name = original.get_name()
        instance = _copy(level.package(original), _local(original))
        for key in inputs[name]:
            tex = shared[SOURCES.get(name, name), key]
            check(EDIT.set_material_instance_texture_parameter_value(instance, key, tex), "Check " + key)
        if name in PALETTE:
            check(EDIT.set_material_instance_vector_parameter_value(
                instance, "BaseColorFactor", ue.LinearColor(*PALETTE[name])), "Check paint tint")
        EDIT.update_material_instance(instance)
        stores.gear.store(instance)
        body.set_material(i, instance)
    stores.gear.store(body)


def models():
    body = ue.load_asset(PARKED)
    mount = ue.load_asset(MOUNT)
    check(isinstance(mount, ue.StaticMesh) and mount.get_num_triangles(0) == 4267 and
          level.package(mount.get_material(0)) == FINISH, "Inspect the turret")
    original, panels, _ = _source()
    materials = [m.material_interface for m in original.get_editor_property("static_materials")]
    materials.append(panels.get_editor_property("materials")[-1].material_interface)
    finished = [ue.load_asset(_local(m)) for m in materials]
    check(all(finished), "Check local vehicle finishes")
    _validate(body, finished)
    seen = set()
    for i, m in enumerate(finished):
        name = materials[i].get_name()
        origin = SOURCES.get(name, name)
        for key in _bindings([materials[i]])[name]:
            value = EDIT.get_material_instance_texture_parameter_value(m, key)
            path = stores.DIR + "T_FL_Patrol_" + origin + "_" + key
            check(value and level.package(value) == path and
                  0 < value.get_editor_property("max_texture_size") <= 2048, "Check local map " + path)
            seen.add(path)
        if name in PALETTE:
            color = EDIT.get_material_instance_vector_parameter_value(m, "BaseColorFactor")
            check(all(abs(a - b) < .001 for a, b in zip(color.to_tuple(), PALETTE[name])), "Check body finish")
    check(len(seen) == 16, "Duplicate vehicle textures")
    return body, mount


def finish():
    require_clean_editor()
    if LIB.does_asset_exist(MOUNT):
        return [level.package(m) for m in models()]
    prepare()
    body = ue.load_asset(PARKED)
    originals = [s.material_interface for s in body.get_editor_property("static_materials")]
    check(all(level.package(m).startswith(PACK) for m in originals), "Check the eight original materials")
    mat = _mount_material("MG_turret_portable_arma_", FINISH, "Mount_")
    mount = _copy(GUN, MOUNT)
    mount.set_material(0, mat)
    stores.gear.store(mount)
    _palette(body, originals)
    return [level.package(m) for m in models()]


MOUNT_BASE = stores.DIR + "SM_FL_PatrolBase"
MOUNT_TOP = stores.DIR + "SM_FL_PatrolHead"
STEEL = stores.DIR + "M_FL_PatrolBarrels"


def _split_original(mesh):
    api = ue.GeometryScript_AssetUtils
    data, result = api.copy_mesh_from_static_mesh(mesh, ue.DynamicMesh(),
        ue.GeometryScriptCopyMeshFromAssetOptions(), ue.GeometryScriptMeshReadLOD())
    check(result == ue.GeometryScriptOutcomePins.SUCCESS, "Could not read turret sections")
    # The FBX was flattened on import. Keep entire connected pieces on
    # their original side of the elevation hinge. Preserve both barrels.
    stand, upper = ue.DynamicMesh(), ue.DynamicMesh()
    count = 0
    for part in data.split_mesh_by_components(None)[1]:
        box = part.get_mesh_bounding_box()
        if box.min.z < 500:
            stand.append_mesh(part, ue.Transform())
        else:
            if box.min.y >= 1200:
                part.clear_material_i_ds(1)
                count += part.get_triangle_count()
            upper.append_mesh(part, ue.Transform())
    check((stand.get_triangle_count(), upper.get_triangle_count(), count) == (1688, 2579, 684)
          and upper.get_max_material_id()[0] == 1, "Unexpected mount sections")
    return stand, upper


def articulate():
    """Separate the existing rigid parts so the tripod stays fixed to the roof."""
    require_clean_editor()
    body, mount = models()
    stand, upper = _split_original(mount)
    if LIB.does_asset_exist(MOUNT_TOP):
        return parts()
    for path in (MOUNT_BASE, STEEL):
        check(not LIB.does_asset_exist(path), "Preserving existing " + path)
    steel = _mount_material("2_", STEEL, "Barrels_")
    for shape, name, surfaces in ((stand, MOUNT_BASE, [mount.get_material(0)]),
                                  (upper, MOUNT_TOP, [mount.get_material(0), steel])):
        config = ue.GeometryScriptCreateNewStaticMeshAssetOptions()
        config.set_editor_property("enable_collision", False)
        config.set_editor_property("enable_recompute_tangents", True)
        item, result = ue.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(shape, name, config)
        check(item and result == ue.GeometryScriptOutcomePins.SUCCESS, "Check mount copy")
        item.modify()
        item.set_editor_property("static_materials", [
            ue.StaticMaterial(material_interface=m, material_slot_name=m.get_name()) for m in surfaces])
        stores.gear.store(item)
    return parts()


def parts():
    vehicle, _ = models()
    stand, upper = ue.load_asset(MOUNT_BASE), ue.load_asset(MOUNT_TOP)
    check(isinstance(stand, ue.StaticMesh) and isinstance(upper, ue.StaticMesh), "Missing turret part")
    check((stand.get_num_triangles(0), upper.get_num_triangles(0)) == (1688, 2579),
          "Check the imported turret geometry")
    check([level.package(p) for p in (stand.get_material(0), upper.get_material(0),
          upper.get_material(1))] == [FINISH, FINISH, STEEL], "Check turret finishes")
    return vehicle, stand, upper


SLOTS = ("patrol_vehicle", "patrol_base", "patrol_head")


def _marker():
    markers = [item for item in level.actors() if isinstance(item, ue.BHArmoredThreat)
               and str(item.get_persistence_id()) == THREAT]
    check(len(markers) == 1 and markers[0].actor_has_tag("BH_Auto_FirstLight_ArmoredThreat"),
          "Check the First Light threat ID and tag")
    position = markers[0].get_actor_location()
    check(any((position - ue.Vector(*xyz)).length() <= 1 for xyz in ((7600, 300, 120), (8125, 410, 92))),
          "Preserving a custom encounter location")
    return markers[0]


def inspect(original_backup):
    import first_light_landing as landing
    report = landing._verify(original_backup)
    marker = _marker()
    models_in_map = tuple(marker.get_editor_property(key) for key in SLOTS)
    check(models_in_map == parts(), "Check the three local patrol meshes")
    report["patrol"] = [level.package(m) for m in models_in_map]
    return report


def preview(original_backup):
    """Only assign art to the recorded marker. Do not move or replace it on disk."""
    import first_light_landing as landing
    require_clean_editor()
    landing._verify(original_backup)
    marker = _marker()
    check(all(not marker.get_editor_property(key) for key in SLOTS), "Preserving existing patrol references")
    meshes = parts()
    folder = level.SAVED / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    folder.mkdir(parents=True, exist_ok=False)
    backup = Path(shutil.copy2(level.FILE, folder / level.FILE.name))
    digest = sha256(backup.read_bytes()).hexdigest()
    check(digest == sha256(level.FILE.read_bytes()).hexdigest(), "Backup mismatch")
    state = drops._snapshot()
    audit = {"hash": digest, "original": str(Path(original_backup).resolve()), "state": state}
    (folder / "patrol-before.json").write_text(json.dumps(audit), encoding="utf-8")
    ue.log("First Light patrol backup " + str(folder))
    with ue.ScopedEditorTransaction("Fit local First Light patrol meshes"):
        marker.modify()
        for slot, mesh in zip(SLOTS, meshes):
            marker.set_editor_property(slot, mesh)
    check(state == drops._snapshot(), "Other level change")
    return {"folder": str(folder), "map": inspect(original_backup), "hash": digest}


def save_preview(directory):
    folder = Path(directory).resolve()
    check(folder.parent == level.SAVED.resolve(), "Unexpected backup directory")
    audit = json.loads((folder / "patrol-before.json").read_text(encoding="utf-8"))
    check(audit["hash"] == sha256(level.FILE.read_bytes()).hexdigest() ==
          sha256((folder / level.FILE.name).read_bytes()).hexdigest(), "Edited level or backup")
    check(not ue.get_editor_subsystem(ue.LevelEditorSubsystem).is_in_play_in_editor(), "Stop PIE")
    check(audit["state"] == drops._snapshot(), "Other level change")
    report = inspect(audit["original"])
    check(not ue.EditorLoadingAndSavingUtils.get_dirty_content_packages() and
          [p.get_name() for p in ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()] == [level.MAP],
          "Expected only the First Light preview")
    check(ue.get_editor_subsystem(ue.LevelEditorSubsystem).save_current_level(), "Level save failed")
    report.update(prior=audit["hash"], saved=sha256(level.FILE.read_bytes()).hexdigest())
    check(report["prior"] != report["saved"], "No map change")
    (folder / "patrol-saved.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


def _crossings(world, marker):
    ignored = ue.GameplayStatics.get_all_actors_of_class(world, ue.Pawn)
    debug = ue.DrawDebugTrace.NONE
    radius, height = ue.get_default_object(ue.BHCharacter).capsule_component.get_scaled_capsule_size()
    for y in (-1110, 0, 240, 410, 560, 1110):
        hit = ue.SystemLibrary.capsule_trace_single_by_profile(
            world, ue.Vector(7860, y, height + 11), ue.Vector(8490, y, height + 11),
            radius, height, "Pawn", False, ignored, debug)
        if y == 410:
            check(hit and hit.to_tuple()[9] == marker, "Missed patrol body")
        else:
            check(not hit, "Blocked lane at Y=" + str(y) + " " + str(hit.to_tuple()[9] if hit else None))
    visibility = ue.TraceTypeQuery.TRACE_TYPE_QUERY1
    for x, z in ((7982, 33), (8125, 95), (8190, 150), (8125, 227), (8125, 275)):
        hit = ue.SystemLibrary.line_trace_single(world, ue.Vector(x, 160, z), ue.Vector(x, 410, z),
                                                visibility, True, ignored, debug)
        if z < 275:
            check(hit and hit.to_tuple()[9] == marker, "Missed armored cover " + str((x, z)))
        else:
            check(not hit, "Oversized blocker above the roof")


def validate_play(player_count=2, dressed=True):
    """Check authored and stock First Light on all PIE peers while on foot."""
    states = []
    for world in ue.EditorLevelLibrary.get_pie_worlds(True):
        people = ue.GameplayStatics.get_all_actors_of_class(world, ue.BHCharacter)
        if not people:
            continue
        check(world.get_name().endswith("L_FirstLight_Graybox"), "Expected First Light")
        view = any(p.is_locally_controlled() for p in people)
        server = any(p.has_authority() for p in people)
        markers = [a for a in ue.GameplayStatics.get_all_actors_of_class(world, ue.BHArmoredThreat)
                   if str(a.get_persistence_id()) == THREAT]
        check(len(markers) == 1, "Expected one live patrol marker")
        marker = markers[0]
        check((marker.get_actor_location() - ue.Vector(8125, 410, 92)).length() < .1 and
              marker.get_actor_rotation().is_near_equal(ue.Rotator(yaw=180), .1), "Check patrol stance")
        pieces = marker.get_components_by_class(ue.StaticMeshComponent)
        solid = [m for m in pieces if m.get_collision_enabled() != ue.CollisionEnabled.NO_COLLISION]
        visible = [m for m in pieces if m.get_editor_property("visible")]
        fitted = view and dressed
        check(len(solid) == 7 and len(pieces) == (10 if fitted else 8), "Check patrol components")
        for piece in solid:
            check(piece.get_editor_property("visible") != fitted and not piece.get_editor_property(
                "generate_overlap_events") and all(piece.get_collision_response_to_channel(channel)
                == ue.CollisionResponseType.ECR_BLOCK for channel in
                (ue.CollisionChannel.ECC_PAWN, ue.CollisionChannel.ECC_VISIBILITY)), "Check armored cover")
        if fitted:
            check(sorted(level.package(m.static_mesh) for m in visible) == sorted([PARKED, MOUNT_BASE, MOUNT_TOP])
                  and all(m.get_collision_enabled() == ue.CollisionEnabled.NO_COLLISION for m in visible),
                  "Check visible body, stationary support and moving gun")
        else:
            check(len(visible) == 8 and all(level.package(m.static_mesh) == "/Engine/BasicShapes/Cube"
                  for m in visible), "Check the base project with no Fab references")
        _crossings(world, marker)
        states.append((server, view))
    check(sum(s for s, _ in states) == 1 and sum(v for _, v in states) == player_count, "Wait for all local players")
    return {"worlds": len(states), "views": player_count, "lanes": 5, "blocks": 7, "rays": 5, "dressed": dressed}


def validate_contact(state):
    """Check a settled test in PIE. Keep the chosen character or boat stationary."""
    check(state in ("clear", "foot", "boat", "destroyed"), "Unknown patrol state")
    tracking = state in ("foot", "boat")
    targets, positions = [], []
    for world in ue.EditorLevelLibrary.get_pie_worlds(True):
        if not world.get_name().endswith("L_FirstLight_Graybox"):
            continue
        markers = [a for a in ue.GameplayStatics.get_all_actors_of_class(world, ue.BHArmoredThreat)
                   if str(a.get_persistence_id()) == THREAT]
        check(len(markers) == 1, "Missing or duplicate patrol")
        marker = markers[0]
        target = marker.get_current_target()
        check(bool(target) == tracking == marker.get_editor_property("has_player_contact"),
              "Target and warning state disagree")
        check((marker.get_armor_integrity_fraction() == 0) == (state == "destroyed"), "Check armor")
        head = next(m for m in marker.get_components_by_class(ue.StaticMeshComponent)
                    if m.get_name() == "BarrelMesh")
        proxy = level.package(head.static_mesh) == "/Engine/BasicShapes/Cube"
        aim = head.get_forward_vector() if proxy else head.get_right_vector()
        up = head.get_up_vector()
        origin = head.get_world_location()
        hinge = origin - aim * 23 - up * 16 if proxy else origin + up * (742 * .023)
        check((hinge - ue.Vector(8125, 410, 233.642)).length() < .1, "Gun slipped from the roof")
        if target:
            if state == "boat":
                check(isinstance(target, ue.BHFieldTransport) and target.is_waterborne(), "Expected launch")
            else:
                check(isinstance(target, ue.BHCharacter) and not target.is_player_incapacitated(),
                      "Expected an active player")
            pos = target.get_actor_location()
            direction = pos + ue.Vector(0, 0, 60) - hinge - up * 16
            check(direction.length() > 60 and aim.dot(direction) / direction.length() > .99984,
                  "Allow the head to finish turning")
            positions.append(pos)
        if state == "destroyed":
            flash = marker.get_component_by_class(ue.PointLightComponent)
            check(abs(aim.z + .55919) < .001 and (not flash or not flash.get_editor_property("visible")),
                  "Gun must rest and flash must be off")
        targets.append(marker.has_authority())
    check(sum(targets) == 1 and targets, "Expected a single First Light authority")
    check(all((p - positions[0]).length() < 2 for p in positions), "Peers disagree on the target")
    return {"worlds": len(targets), "state": state}

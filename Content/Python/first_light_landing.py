"""Bind the scanned launch to the local First Light level and inspect in PIE.

Run prepare(), then preview(original_backup). Verify in Play before save_preview.
The stock level runs with its existing watercraft meshes when this kit is absent.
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

SOURCE = "/Game/Fab/Megascans/3D/Wooden_Boat_vemgdcmbw/Medium/vemgdcmbw_tier_2/StaticMeshes/vemgdcmbw_tier_2"
BOAT = stores.DIR + "SM_FL_CargoBoat"
FINISH = stores.DIR + "MI_FL_CargoBoat"
CACHE_ID = "FirstLightSalvageCache01"
BANKS = {
    "RiverSlab": "/Game/Fab/Megascans/3D/Tundra_Mossy_Boulder_vivvecldw/Medium/vivvecldw_tier_2/StaticMeshes/vivvecldw_tier_2",
    "RiverStone": "/Game/Fab/Megascans/3D/Mossy_Forest_Boulder_wfstcdnaw/Medium/wfstcdnaw_tier_2/StaticMeshes/wfstcdnaw_tier_2",
    "Quay": "/Game/Fab/Megascans/3D/Industrial_Abandoned_Factory_Wall_Set_Concrete_Modular_01_yl2pdd0iy/Medium/SM_yl2pdd0iy_tier_2/StaticMeshes/SM_yl2pdd0iy_4",
    "DockPost": "/Game/Fab/Megascans/3D/Wooden_Post_tgnicbnfa/Medium/tgnicbnfa_tier_2/StaticMeshes/tgnicbnfa_tier_2",
    "DockTie": "/Game/Fab/Megascans/3D/Industrial_Dock_Mooring_Bollard_Metal_Painted_03_ydmcbits/Medium/SM_ydmcbits_tier_2/StaticMeshes/SM_ydmcbits_tier_2",
}
ROCK, STONE, WALL, POST, TIE = (stores.DIR + "SM_FL_" + name for name in BANKS)
check = level.check


def _model():
    model = ue.load_asset(BOAT)
    check(isinstance(model, ue.StaticMesh) and model.get_material(0) == ue.load_asset(FINISH),
          "Check local hull and material")
    check(stores.EDIT.has_material_usage(model.get_material(0), ue.MaterialUsage.MATUSAGE_NANITE),
          "Check hull material usage")
    check((model.get_bounds().box_extent - ue.Vector(49.38, 200.85, 19.74)).length() < 0.5,
          "Check hull units and orientation")
    return model


def prepare():
    require_clean_editor()
    stores.scan_copy(SOURCE, BOAT, FINISH)
    prepare_banks()
    return _model().get_name()


def prepare_banks():
    """Prepare the three optional bank scans without changing their parent materials."""
    for name, path in BANKS.items():
        stores.scan_copy(path, stores.DIR + "SM_FL_" + name, stores.DIR + "MI_FL_" + name)
    _quay_finish()


def foreshore():
    # The detailed steep face of the Nordic cliff points toward local +Y.
    # Turn it inwards. Keep the flat, open back underneath the forest.
    result = {}
    for side in (-1, 1):
        for i in range(4):
            key = f"Foreshore_{side}_{i}"
            path, (x, _, z), yaw, roll, scale, pitch = level.LEGACY_PROPS[key]
            result[key] = path, (x, 300 + side * 1480, z), yaw + 180, roll, scale, pitch
        # The larger background scan has an open skirt. Keep it behind the
        # waterline, well clear of the channel and the upper edge of the quay.
        name = f"Bank_{side}"
        rock, _, _, roll, scale, pitch = level.LEGACY_PROPS[name]
        result[name] = rock, (11091, 300 + side * 2690, -398), 0 if side < 0 else 180, roll, scale, pitch
    rock, _, _, roll, scale, pitch = level.LEGACY_PROPS["Landfall"]
    result["Landfall"] = rock, (15340, 323, -653), -87, roll, scale, pitch
    return result


def _turn_cliffs():
    table = {a.get_actor_label(): a for a in level.actors()}
    for name, (_, point, yaw, _, _, _) in foreshore().items():
        item = table["FL_Fab_" + name]
        item.modify()
        item.set_actor_location_and_rotation(ue.Vector(*point), ue.Rotator(yaw=yaw), False, False)


def _quay_finish():
    # Reduce the pale, dry masonry albedo for the sheltered, damp quay.
    mat = ue.load_asset(stores.DIR + "MI_FL_Quay")
    check(stores.EDIT.set_material_instance_vector_parameter_value(
        mat, "BaseColor Tint", ue.LinearColor(.19, .21, .20, 1)), "Check quay tint")
    stores.EDIT.update_material_instance(mat)
    stores.gear.store(mat)


def hardware():
    props = {}
    for i, y in enumerate((-177, 38, 551, 774)):
        props[f"DockPost_{i}"] = POST, (12311, y, -17 - (i % 2) * 6), 9 * i, 0
    for i, y in enumerate((-139, 725)):
        props[f"DockTie_{i}"] = TIE, (12381, y, 119), 90 if i else -90, 0
    return props



def banks():
    """Rock skirts cover the open bottom edges of the original cliff scans."""
    result = {}
    for side in (-1, 1):
        for i, (x, depth, height, yaw, scale) in enumerate((
                (9060, 1190, -113, -12, 1.03), (9860, 1210, -84, 3, 1.14),
                (10650, 1160, -138, 175, .99), (11420, 1170, -88, 189, 1.06),
                (12200, 1200, -124, -7, 1.09), (12985, 1160, -79, 184, 1.17))):
            angle = yaw if side == 1 else 180 - yaw
            result[f"Riprap_{side}_{i}"] = (
                ROCK, (x + 73 * side, 300 + side * depth, height), angle, 0, (scale, scale, scale), 0)
        for i, (x, depth, yaw, scale) in enumerate((
                (8930, 905, -45, 1.2), (9115, 913, 168, .74),
                (9780, 970, 14, 1.45), (10036, 952, 31, 1.02),
                (11096, 942, 88, 1.32), (11351, 892, 168, .78),
                (11944, 889, -63, 1.04), (12105, 872, 149, .77),
                (12495, 755, -84, 1.38), (12681, 670, 178, 1.17))):
            result[f"Waterline_{side}_{i}"] = (
                STONE, (x + side * 52, 300 + side * depth, -55 * scale),
                (yaw + 24 * side) * side, 0, (scale, scale, scale), 0)
    # Panel pivots sit at one end of the scanned 250 cm wall. The top edge
    # meets the deck at 120 cm, with the foot 55 cm below the waterline.
    for i in range(4):
        result[f"QuayFace_{i}"] = WALL, (12325, -200 + 250 * i, -55), 90, 0
    for i in range(3):
        result[f"QuaySouth_{i}"] = WALL, (12325 + 242 * i, -199, -55), 0, 0, (.97, 1, 1), 0
        result[f"QuayNorth_{i}"] = WALL, (13051 - 242 * i, 799, -55), 180, 0, (.97, 1, 1), 0
    result.update(hardware())
    return result


def _place_banks():
    loaded = {path: ue.load_asset(path) for path in (ROCK, STONE, WALL, POST, TIE)}
    check(all(loaded.values()), "Run prepare_banks first")
    names = {a.get_actor_label() for a in level.actors()}
    check(not names.intersection("FL_Fab_" + key for key in banks()), "Preserving bank placement")
    for name, spec in banks().items():
        level.place(name, spec, loaded)
    _turn_cliffs()


def _retained(state):
    # level.inspect independently verifies the eleven corrected terrain poses.
    keys = {"FL_Fab_" + name for name in foreshore()}
    for data in state["actors"].values():
        if data["label"] in keys:
            data.pop("pose", None)
    return state


def _state():
    current = drops._snapshot()
    added = {"FL_Fab_" + key for key in banks()}
    current["actors"] = {guid: data for guid, data in current["actors"].items() if data["label"] not in added}
    return _retained(current)


def _verify(original_backup):
    result = level.inspect(original_backup)
    stores.kit()
    drops.inspect()
    check(drops._kit().get_editor_property("cargo_boat") == _model(), "Check PlayerStart boat reference")
    check(result["bank_scans"] == len(banks()), "Check shoreline")
    result["boat"] = BOAT
    return result


def preview(original_backup):
    require_clean_editor()
    level.inspect(original_backup)
    stores.kit()
    drops.inspect()
    kit = drops._kit()
    check(not kit.get_editor_property("cargo_boat"), "Preserving existing boat")
    model = _model()
    folder = level.SAVED / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    folder.mkdir(parents=True, exist_ok=False)
    backup = Path(shutil.copy2(level.FILE, folder / level.FILE.name))
    digest = sha256(backup.read_bytes()).hexdigest()
    check(digest == sha256(level.FILE.read_bytes()).hexdigest(), "Backup mismatch")
    state = drops._snapshot()
    audit = {"hash": digest, "original": str(Path(original_backup).resolve()), "state": state}
    (folder / "landing-before.json").write_text(json.dumps(audit), encoding="utf-8")
    ue.log("First Light landing backup " + str(folder))
    with ue.ScopedEditorTransaction("Assign the scanned First Light boat"):
        kit.modify()
        kit.set_editor_property("cargo_boat", model)
        _place_banks()
    check(_retained(state) == _state(), "Other actor or equipment changed")
    return {"folder": str(folder), "map": _verify(original_backup), "hash": digest}


def save_preview(directory):
    folder = Path(directory).resolve()
    check(folder.parent == level.SAVED.resolve(), "Unexpected backup directory")
    audit = json.loads((folder / "landing-before.json").read_text(encoding="utf-8"))
    check(audit["hash"] == sha256(level.FILE.read_bytes()).hexdigest() ==
          sha256((folder / level.FILE.name).read_bytes()).hexdigest(), "Edited level or backup")
    check(_retained(audit["state"]) == _state(), "Other actor or equipment changed")
    report = _verify(audit["original"])
    check(not ue.EditorLoadingAndSavingUtils.get_dirty_content_packages() and
          [p.get_name() for p in ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()] == [level.MAP],
          "Expected only the First Light preview")
    check(ue.get_editor_subsystem(ue.LevelEditorSubsystem).save_current_level(), "Map save failed")
    report.update(prior=audit["hash"], saved=sha256(level.FILE.read_bytes()).hexdigest())
    check(report["prior"] != report["saved"], "No map change")
    (folder / "landing-saved.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


def validate_play(player_count=2, dressed=True, collected=False):
    """Read a fresh local network run. Call again after a contested pickup, before boarding."""
    states = []
    for world in ue.EditorLevelLibrary.get_pie_worlds(True):
        def actors(kind):
            return ue.GameplayStatics.get_all_actors_of_class(world, kind)

        people = actors(ue.BHCharacter)
        if not people:
            continue
        check(world.get_name().endswith("L_FirstLight_Graybox"), "Expected First Light")
        view = any(p.is_locally_controlled() for p in people)
        server = any(p.has_authority() for p in people)
        water = [a for a in actors(ue.BHWaterSurface)
                 if str(a.get_editor_property("water_id")) == "FirstLightWaterRoute01"]
        check(len(water) == 1, "Expected one live channel")
        volume = water[0]
        check((volume.get_actor_location() - ue.Vector(10700, 300, 0)).length() < .1 and
              (volume.get_surface_extents() - ue.Vector(2000, 900, 120)).length() < .1 and
              volume.contains_world_location(ue.Vector(8925, 300, 0)), "Check water footprint")
        check(not any(volume.contains_world_location(ue.Vector(*p)) for p in
                      ((5250, 1060, 90), (6250, 420, 90), (8000, 0, 97))), "Water on dry ground")
        channel = volume.get_component_by_class(ue.StaticMeshComponent)
        check(not channel.get_editor_property("hidden_in_game") and
              (not dressed or level.package(channel.get_material(0)) == level.RIVER), "Check visible river")

        boats = [a for a in actors(ue.BHFieldTransport)
                 if str(a.get_editor_property("persistence_id")) == "FirstLightWatercraft01"]
        check(len(boats) == 1 and boats[0].is_waterborne(), "Expected the placed launch")
        boat = boats[0]
        check((boat.get_actor_location() - ue.Vector(8925, 300, 0)).length() < .1 and
              boat.get_actor_rotation().is_near_equal(ue.Rotator(), .1), "Check berth and pitch")
        check(boat.get_cargo_supply() == 15 and str(boat.get_cargo_source_sector_id()) == "WesternFOB" and
              str(boat.get_cargo_destination_sector_id()) == "EasternDepot", "Check authored cargo")
        hull = boat.get_component_by_class(ue.BoxComponent)
        check((hull.get_scaled_box_extent() - ue.Vector(220, 66, 52)).length() < .1, "Check launch collision")
        models = {m.get_name(): m for m in boat.get_components_by_class(ue.StaticMeshComponent)}
        check(not any(models[name].get_editor_property("visible") for name in
                      ("CabMesh", "ChassisMesh", "HoodMesh", "Wheel1", "Wheel2", "Wheel3", "Wheel4")),
              "Visible truck parts")
        for name, mesh in (("WatercraftHullMesh", BOAT), ("WatercraftDeckMesh", stores.REFERENCES["supply_case"]),
                           ("WatercraftConsoleMesh", stores.REFERENCES["rusted_case"])):
            part = models[name]
            check(part.get_editor_property("visible") and
                  part.get_collision_enabled() == ue.CollisionEnabled.NO_COLLISION and
                  (level.package(part.static_mesh) == mesh) == (view and dressed), "Check " + name)

        items = [a for a in actors(ue.BHSalvagePickup) if str(a.get_persistence_id()) == CACHE_ID]
        check(len(items) == (0 if collected else 1), "Check the shared salvage ID")
        if items:
            item = items[0]
            parts = item.get_components_by_class(ue.StaticMeshComponent)
            skins = [p for p in parts if p.component_has_tag("BH_FL_StoreModel")]
            check(item.get_quantity() == 30 and item.get_actor_enable_collision() and
                  len(skins) == (3 if view and dressed else 0) and
                  all(p.get_collision_enabled() == ue.CollisionEnabled.NO_COLLISION for p in skins),
                  "Check salvage amount or presentation")
        if server:
            save = ue.get_game_instance_subsystem(ue.GameplayStatics.get_game_instance(world), ue.BHSaveSubsystem)
            check(save.is_world_item_consumed(CACHE_ID) == collected, "Check server pickup record")
        states.append((server, view))
    check(sum(a for a, _ in states) == 1 and sum(v for _, v in states) == player_count, "Wait for all local players")
    return {"worlds": len(states), "views": player_count, "cargo": 15, "water": 1, "cache": 0 if collected else 30}


def validate_helm():
    """Check the original cargo and the driver on each peer while stopped in PIE."""
    positions = []
    seats = 0
    local = 0
    servers = 0
    for world in ue.EditorLevelLibrary.get_pie_worlds(True):
        if not world.get_name().endswith("L_FirstLight_Graybox"):
            continue
        boats = [a for a in ue.GameplayStatics.get_all_actors_of_class(world, ue.BHFieldTransport)
                 if str(a.get_editor_property("persistence_id")) == "FirstLightWatercraft01"]
        check(len(boats) == 1, "Expected one First Light launch")
        boat = boats[0]
        positions.append(boat.get_actor_location())
        servers += int(boat.has_authority())
        local += int(boat.is_locally_controlled())
        check(boat.get_cargo_supply() == 15 and str(boat.get_cargo_source_sector_id()) == "WesternFOB" and
              str(boat.get_cargo_destination_sector_id()) == "EasternDepot", "Check the manifest")
        crew = [p for p in ue.GameplayStatics.get_all_actors_of_class(world, ue.BHCharacter)
                if p.get_attach_parent_actor() == boat]
        # A hidden character can lose relevance to a non-driving observer.
        if not crew and not (boat.has_authority() or boat.is_locally_controlled()):
            continue
        check(len(crew) == 1, "Expected the seated driver")
        person = crew[0]
        offset = person.root_component.get_editor_property("relative_location")
        check((offset - ue.Vector(-55, 0, 55)).length() < 1 and not person.get_actor_enable_collision()
              and person.get_editor_property("hidden") and
              person.character_movement.get_editor_property("movement_mode") == ue.MovementMode.MOVE_NONE,
              "A seated driver must stay attached with walking and collision off")
        seats += 1
    check(servers == 1 and local == 1 and len(positions) >= 2, "Board in a local multiplayer PIE session")
    check(all((a - positions[0]).length() < 10 for a in positions), "Wait for all peers to stop")
    return {"worlds": len(positions), "seats": seats, "location": positions[0].to_tuple()}

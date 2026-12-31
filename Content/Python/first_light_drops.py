"""Connect the two local Quixel scans to the dressed First Light start.

preview() backs up the clean map. save_preview(directory) saves only this
level. inspect() reads the level. validate_play() is read-only during PIE.
"""
from datetime import datetime, timezone
from hashlib import sha256
import json
from pathlib import Path
import shutil

import unreal
import dress_first_light_fab as level
from first_light_scenery import scan
from import_first_light_fab import require_clean_editor

ITEMS = {
    "ammunition_tin": (scan("Military_Trenches_Storage_Box_Metal_S_vlqjdga", "SM_"), (20, 14, 14)),
    "medical_pouch": (scan("Urban_Camping_Gear_Pouch_Canvas_Worn_01_ycgfdenh", "SM_"), (29, 20, 12)),
}


def _kit():
    starts = [a for a in level.actors() if isinstance(a, unreal.PlayerStart)
              and a.actor_has_tag("BH_Auto_FirstLight")]
    level.check(len(starts) == 1 and starts[0].get_actor_label() == "FL_PlayerStart", "Check PlayerStart")
    refs = starts[0].get_components_by_class(unreal.BHSquadmateAppearanceComponent)
    level.check(len(refs) == 1 and refs[0].get_editor_property("uniform"), "Dress First Light first")
    return refs[0]


def _assets():
    items = {}
    for name, (path, size) in ITEMS.items():
        item = unreal.EditorAssetLibrary.load_asset(path)
        level.check(isinstance(item, unreal.StaticMesh), "Missing " + path)
        extent = item.get_bounds().box_extent.to_tuple()
        level.check(all(abs(x * 2 - y) <= 1 for x, y in zip(extent, size)), "Check units for " + name)
        material = item.get_material(0)
        level.check(material and level.package(material).startswith(path.split("/StaticMeshes/")[0]),
                    "Missing scan material for " + name)
        slots = {str(t.parameter_info.name) for t in material.get_editor_property("texture_parameter_values")
                 if t.parameter_value}
        level.check({"BaseColorTexture", "NormalTexture", "MetallicRoughnessTexture"} <= slots,
                    "Check surface maps for " + name)
        items[name] = item
    return items


def prepare_materials():
    """Enable the Nanite usage only on these two newly imported local instances."""
    require_clean_editor()
    editor = unreal.MaterialEditingLibrary
    usage = unreal.MaterialUsage.MATUSAGE_NANITE
    todo = []
    for mesh in _assets().values():
        material = mesh.get_material(0)
        if (not mesh.get_editor_property("nanite_settings").get_editor_property("enabled")
                or editor.has_material_usage(material, usage)):
            continue
        level.check(isinstance(material, unreal.MaterialInstanceConstant) and
                    level.package(material.get_base_material()) == "/Game/Fab/Materials/Standard/M_MS_Base" and
                    not editor.has_material_usage_override(material, usage), "Inspect local material settings")
        todo.append(material)
    if not todo:
        return []
    folder = level.SAVED / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    folder.mkdir(parents=True, exist_ok=False)
    content = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
    for material in todo:
        source = content / (level.package(material)[len("/Game/"):] + ".uasset")
        backup = Path(shutil.copy2(source, folder / source.name))
        level.check(sha256(backup.read_bytes()).digest() == sha256(source.read_bytes()).digest(), "Backup mismatch")
    with unreal.ScopedEditorTransaction("Use the two Quixel supply materials with Nanite"):
        for material in todo:
            material.modify()
            editor.set_material_usage_override(material, usage, True, True)
            editor.update_material_instance(material)
            level.check(editor.has_material_usage(material, usage), "Missing Nanite on " + material.get_name())
    for material in todo:
        level.check(unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False),
                    "Could not save " + material.get_name())
    return [str(folder)] + [material.get_name() for material in todo]


def _snapshot():
    actors = level.actors()
    state = {a.get_editor_property("actor_guid").export_text(): level.details(a) for a in actors}
    level.check(len(state) == len(actors), "Duplicate actor GUID")
    kit = _kit()
    retained = {name: level.package(kit.get_editor_property(name))
                for name in ("uniform", "rifle", "optic", "fire_motion", "reload_motion")}
    return {"actors": state, "equipment": retained}


def inspect():
    kit = _kit()
    assets = _assets()
    for name, mesh in assets.items():
        level.check(kit.get_editor_property(name) == mesh, "Check " + name)
    return {name: item.get_name() for name, item in assets.items()}


def preview():
    require_clean_editor()
    kit = _kit()
    items = _assets()
    level.check(all(not kit.get_editor_property(name) for name in items), "Preserving existing references")
    folder = level.SAVED / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    folder.mkdir(parents=True, exist_ok=False)
    backup = Path(shutil.copy2(level.FILE, folder / level.FILE.name))
    digest = sha256(backup.read_bytes()).hexdigest()
    level.check(sha256(level.FILE.read_bytes()).hexdigest() == digest, "Backup mismatch")
    before = _snapshot()
    (folder / "drops-before.json").write_text(json.dumps({"hash": digest, "state": before}), encoding="utf-8")
    with unreal.ScopedEditorTransaction("Assign the two First Light supply meshes"):
        kit.modify()
        for name, mesh in items.items():
            kit.set_editor_property(name, mesh)
    level.check(_snapshot() == before, "Actor or existing equipment change")
    return {"folder": str(folder), "references": inspect(), "actors": len(before["actors"]), "hash": digest}


def save_preview(directory):
    folder = Path(directory).resolve()
    level.check(folder.parent == level.SAVED.resolve(), "Expected a local First Light backup")
    before = json.loads((folder / "drops-before.json").read_text(encoding="utf-8"))
    level.check(before["hash"] == sha256(level.FILE.read_bytes()).hexdigest() ==
                sha256((folder / level.FILE.name).read_bytes()).hexdigest(), "Map or backup changed")
    level.check(_snapshot() == before["state"], "Actors or original equipment changed")
    items = inspect()
    level.check(not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
                and [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()] == [level.MAP],
                "Expected only the First Light map to be dirty")
    level.check(unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level(), "Map save failed")
    report = {"references": items, "prior": before["hash"], "saved": sha256(level.FILE.read_bytes()).hexdigest()}
    level.check(report["prior"] != report["saved"], "No map change")
    (folder / "drops-saved.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


def _compare_drops(server, peer):
    # A replicated spawn uses tenths of a centimetre. Comparing rounded
    # whole centimetres can disagree on opposite sides of a half centimetre.
    remaining = list(server)
    for item in peer:
        def delta(other):
            return max(abs(a - b) for a, b in zip(item[1:4], other[1:4]))

        choices = [other for other in remaining if item[0] == other[0] and item[-1] == other[-1]]
        best = min(choices, key=delta, default=None)
        level.check(best is not None and delta(best) <= .051, "Unexpected pickup on peer " + str(item))
        remaining.remove(best)
    # Hidden, consumed pickups can fall out of network relevancy. Every
    # available item must still have exactly one matching peer instance.
    level.check(all(i[-1] for i in remaining), "Missing live pickup on peer " + str(remaining))


def validate_stores():
    """Compare First Light's four fixed stores, including after a guest returns."""
    rows = []
    for world in unreal.EditorLevelLibrary.get_pie_worlds(True):
        players = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.BHCharacter)
        if not players:
            continue
        level.check(world.get_name().endswith("L_FirstLight_Graybox"), "Expected First Light")
        stores = []
        for item in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.BHSupplyBase):
            if item.is_runtime_supply() or not any(item.actor_has_tag(t) for t in
                    ("BH_Auto_FirstLight", "BH_Auto_FieldResupply")):
                continue
            spent = item.is_consumed()
            mesh = next((p for p in item.get_components_by_class(unreal.StaticMeshComponent)
                         if p.get_name() == "SupplyMesh"), None)
            collision = unreal.CollisionEnabled.NO_COLLISION if spent else unreal.CollisionEnabled.QUERY_ONLY
            level.check(mesh and mesh.get_collision_enabled() == collision and
                        bool(item.get_editor_property("hidden")) == spent, "Bad store " + item.get_name())
            stores.append((item.get_name(), spent))
        level.check(len(stores) == 4, "Wait for all four fixed stores")
        rows.append((any(p.has_authority() for p in players),
                     any(p.is_locally_controlled() for p in players), sorted(stores)))
    level.check(sum(int(a) for a, _, _ in rows) == 1 and sum(int(v) for _, v, _ in rows) == 2,
                "Expected one server and two players")
    expected = next(data for authority, _, data in rows if authority)
    for _, _, data in rows:
        level.check(data == expected, "Fixed stores differ from the server " + str(data))
    return expected


def validate_play():
    """After combat and replication, compare visible drops and consumed state."""
    results = []
    for world in unreal.EditorLevelLibrary.get_pie_worlds(True):
        players = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.BHCharacter)
        if not players:
            continue
        level.check(world.get_name().endswith("L_FirstLight_Graybox"), "Expected First Light")
        view = any(p.is_locally_controlled() for p in players)
        items = []
        for item in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.BHSupplyBase):
            point = item.get_actor_location()
            if not item.is_runtime_supply() or not (-300 <= point.x <= 8700 and abs(point.y) <= 1500):
                continue
            ammo = isinstance(item, unreal.BHAmmoSupply)
            if not ammo and not isinstance(item, unreal.BHMedicalSupply):
                continue
            kind = "ammunition_tin" if ammo else "medical_pouch"
            name = item.get_name()
            parts = item.get_components_by_class(unreal.StaticMeshComponent)
            target = next((p for p in parts if p.get_name() == "SupplyMesh"), None)
            level.check(target and item.is_consumed() == bool(item.get_editor_property("hidden")),
                        "Check target or actor visibility on " + name)
            items.append((kind, *(round(x, 4) for x in point.to_tuple()), item.is_consumed()))
            if item.is_consumed():
                level.check(target.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION,
                            "Consumed supply still interactive " + name)
                continue

            level.check(item.actor_has_tag("BH_FL_DropTarget") and
                        target.get_collision_enabled() == unreal.CollisionEnabled.QUERY_ONLY and
                        target.get_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY) ==
                        unreal.CollisionResponseType.ECR_BLOCK and
                        not target.get_editor_property("generate_overlap_events") and
                        not target.get_editor_property("can_ever_affect_navigation"), "Check target on " + name)
            ground = unreal.SystemLibrary.line_trace_single_for_objects(
                world, point + unreal.Vector(0, 0, 40), point - unreal.Vector(0, 0, 40),
                [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [item], unreal.DrawDebugTrace.NONE, True)
            level.check(ground and abs(ground.to_tuple()[5].z - point.z) < .25, "Check floor on " + name)
            models = [p for p in parts if p.component_has_tag("BH_FL_DropModel")]
            level.check(len(models) == int(view) and len(parts) == 1 + int(view), "Unexpected parts on " + name)
            if view:
                model = models[0]
                level.check(level.package(model.static_mesh) == ITEMS[kind][0]
                            and target.get_editor_property("hidden_in_game")
                            and not model.get_editor_property("hidden_in_game")
                            and model.get_editor_property("visible")
                            and not model.get_editor_property("can_ever_affect_navigation")
                            and not model.get_editor_property("generate_overlap_events")
                            and not model.get_editor_property("replicates")
                            and model.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION,
                            "Check visible scan on " + name)
                base = model.get_world_location().z + model.static_mesh.get_bounding_box().min.z
                level.check(abs(base - point.z) < .1, "Floating scan on " + name)
        authority = any(p.has_authority() for p in players)
        results.append(("view" if view else "server", sorted(items), authority))
    level.check(sum(role == "view" for role, _, _ in results) == 2, "Expected two PIE players")
    server = [items for _, items, authority in results if authority]
    level.check(len(server) == 1 and {i[0] for i in server[0]} == set(ITEMS), "Wait for both kinds of pickup")
    for _, items, authority in results:
        if not authority:
            _compare_drops(server[0], items)
    return [role for role, _, _ in results], server[0]

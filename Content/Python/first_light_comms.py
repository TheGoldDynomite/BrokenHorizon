"""Fit the four communications-yard cover faces without moving gameplay actors.

Keep the existing four relay actors and fit their new cabinets in two
outward-facing rows. The original four
blockers still own movement, sight and navigation on every machine.
"""
from datetime import datetime, timezone
from hashlib import sha256
import json
from pathlib import Path
import shutil

import unreal

import first_light_scenery as scene
import first_light_stores as stores
from import_first_light_fab import require_clean_editor

RELAYS = {f"Relay_{side}_{index}" for side in (-1, 1) for index in range(2)}
GROUPS = {
    "FL_CompoundCoverSouth": ("FieldLoad_",),
    "FL_CompoundCoverNorth": ("Issue_",),
    "FL_CommsConsoleCoverSouth": ("Relay_-1_", "Panel_-1_", "Shelf_-1_"),
    "FL_CommsConsoleCoverNorth": ("Relay_1_", "Panel_1_", "Shelf_1_"),
}


def layout(pallet):
    parts = {}
    for side, cx in ((-1, 6500), (1, 6800)):
        for face in (-1, 1):
            for index in range(5):
                reuse = face == -side and index in (1, 3)
                name = f"Relay_{side}_{index // 2}" if reuse else f"Panel_{side}_{face}_{index}"
                # Use a solid cabinet at each exposed end and fill the lower
                # shelf of each open switchboard to match the trace blocker.
                pattern = {(-1, -1): "LISIL", (-1, 1): "LLSIL", (1, -1): "LISLL", (1, 1): "LSIIL"}
                kind = pattern[side, face][index]
                x = cx + (index - 2) * 80
                y = side * 420
                yaw = 180 if face > 0 else 0
                if kind == "L":
                    parts[name] = (stores.LOCKER, (x, y + face * 40, 7), 180 - yaw, 0, (1.18, 1.54, .99), 0)
                elif kind == "I":
                    parts[name] = (stores.ISOLATOR, (x, y + face * 40, 7), yaw, 0, (.94, 1.1, 1), 0)
                else:
                    point = (x + face * 1.1, y + face * 36.3, 7)
                    parts[name] = (stores.CABINET, point, yaw, 0, (1.22, 1.12, 1.2), 0)
                    for n in range(3):
                        pos = (x, y + face * 43, 7.5 + 22.7 * n)
                        parts[f"Shelf_{side}_{face}_{n}"] = (scene.CASE, pos, yaw, 0, (.96, .88, .90), 0)

    for column in (-1, 1):
        x = 5350 + 65 * column
        parts[f"FieldLoad_Base_{column}"] = (pallet, (x, -430, 7.5), 0, 0, (1.05, 1.18, 1), 0)
        for slot in range(4):
            for tier in range(2):
                yaw = 90 if (slot + tier + column) % 3 == 0 else -90
                centre = (x + (slot % 2 - .5) * 65, -430 + (slot // 2 - .5) * 70, 25 + 79 * tier)
                parts[f"FieldLoad_{column}_{slot}_{tier}"] = (scene.STOCK, centre, yaw, 0, (.84, .98, 1.04), 0)

        x = 5600 + 65 * column
        # The sloped tarpaulin belongs on top. Keep cases on a level surface.
        parts[f"Issue_Base_{column}"] = (scene.TARP, (x, 430, 57), 90 * column, 0, (.93, 1.28, 1.18), 0)
        for slot in range(4):
            for tier in range(2):
                yaw = 90 * (1 if (slot + column + tier) % 3 else -1)
                centre = (x + (slot % 2 - .5) * 65, 430 + (slot // 2 - .5) * 70, 7 + 25.2 * tier)
                parts[f"Issue_{column}_{slot}_{tier}"] = (scene.CASE, centre, yaw, 0, (1.03, 1.04, 1), 0)
    return parts


def inspect(table, placed):
    import dress_first_light_fab as level
    for label, prefixes in GROUPS.items():
        base = table[label]
        level.check(base.static_mesh_component.get_editor_property("hidden_in_game"), "Exposed " + label)
        centre, half = base.get_actor_bounds(False)
        bounds = [actor.get_actor_bounds(False) for key, actor in placed.items()
                  if key.removeprefix("FL_Fab_").startswith(prefixes)]
        level.check(len(bounds) == (16 if "Console" in label else 18), "Missing modules on " + label)
        for axis in ("x", "y", "z"):
            for side in (-1, 1):
                edge = max(side * getattr(c - centre, axis) + getattr(r, axis) for c, r in bounds)
                level.check(abs(edge - getattr(half, axis)) < 9, "Check cover envelope " + label)
    for name, actor in placed.items():
        if name.startswith(("FL_Fab_Panel_-1_", "FL_Fab_Panel_1_", "FL_Fab_Relay_")):
            comp = actor.static_mesh_component
            material = comp.get_material(0)
            level.check(material == comp.static_mesh.get_material(0) and material and
                        stores.EDIT.has_material_usage(material, unreal.MaterialUsage.MATUSAGE_NANITE),
                        "Check " + name)
    stores.validate_supply_settings(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world())
    return stores.kit()


def _unchanged():
    import first_light_drops as drops
    state = drops._snapshot()
    state["supplies"] = drops.inspect()
    # Omit only new local meshes. The old and new relay geometry is checked by level.inspect.
    added = {"FL_Fab_" + key for key in layout(drops.level.PALLET) if key not in RELAYS}
    for guid, data in list(state["actors"].items()):
        label = data["label"]
        if label in added:
            del state["actors"][guid]
        elif label.startswith("FL_Fab_") and label[7:] in RELAYS:
            for key in ("pose", "mesh", "materials"):
                data.pop(key, None)
    return state


def preview(original_backup):
    """Upgrade the saved cover and supply pass in one reversible editor transaction."""
    import dress_first_light_fab as level
    import first_light_drops as drops
    require_clean_editor()
    level.inspect(original_backup, legacy_comms=True)
    loaded = level.assets()
    stores.models()
    level.check(all(not drops._kit().get_editor_property(name) for name in stores.REFERENCES),
                "Preserving existing PlayerStart equipment")
    table = {a.get_actor_label(): a for a in level.actors()}
    level.check(all(not table[label].static_mesh_component.get_editor_property("hidden_in_game")
                    for label in GROUPS), "Preserving custom cover")
    changes = layout(level.PALLET)
    level.check(changes.keys() & level.LEGACY_PROPS.keys() == RELAYS, "Unexpected name collision")
    state = _unchanged()
    folder = level.SAVED / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    folder.mkdir(exist_ok=False, parents=True)
    backup = Path(shutil.copy2(level.FILE, folder / level.FILE.name))
    digest = sha256(backup.read_bytes()).hexdigest()
    level.check(sha256(level.FILE.read_bytes()).hexdigest() == digest, "Backup mismatch")
    audit = {"original": str(Path(original_backup).resolve()), "hash": digest, "state": state}
    (folder / "comms-before.json").write_text(json.dumps(audit), encoding="utf-8")
    unreal.log("First Light comms backup " + str(folder))
    with unreal.ScopedEditorTransaction("Dress First Light stores and relay banks"):
        stores.kit(apply=True)
        stores.restore_first_light_defaults(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), True)
        for label in GROUPS:
            component = table[label].static_mesh_component
            component.modify()
            component.set_hidden_in_game(True)
        for name, spec in changes.items():
            if name not in RELAYS:
                level.place(name, spec, loaded)
                continue
            actor = table["FL_Fab_" + name]
            path, location, yaw, _, scale, _ = spec
            actor.modify()
            actor.static_mesh_component.modify()
            actor.static_mesh_component.set_static_mesh(loaded[path])
            actor.set_actor_location_and_rotation(unreal.Vector(*location), unreal.Rotator(yaw=yaw), False, False)
            actor.set_actor_scale3d(unreal.Vector(*scale))
    level.check(_unchanged() == state, "Unexpected actor or equipment change")
    return {"folder": str(folder), "map": level.inspect(original_backup), "hash": digest}


def save_preview(directory):
    import dress_first_light_fab as level
    folder = Path(directory).resolve()
    level.check(folder.parent == level.SAVED.resolve(), "Unexpected backup directory")
    audit = json.loads((folder / "comms-before.json").read_text(encoding="utf-8"))
    level.check(audit["hash"] == sha256(level.FILE.read_bytes()).hexdigest() ==
                sha256((folder / level.FILE.name).read_bytes()).hexdigest(), "Edited level or backup")
    report = level.inspect(audit["original"])
    level.check(_unchanged() == audit["state"], "Other data changed")
    level.check(not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages() and
                [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()] == [level.MAP],
                "Expected only the First Light preview")
    level.check(unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level(), "Map save failed")
    report.update(prior=audit["hash"], saved=sha256(level.FILE.read_bytes()).hexdigest())
    level.check(report["prior"] != report["saved"], "No map change")
    (folder / "comms-saved.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


def validate_cover_edges():
    """In PIE, trace both ends and both faces of each dressed blocker at three heights."""
    import validate_first_light_cover as routes
    hits = []
    for world in unreal.EditorLevelLibrary.get_pie_worlds(True):
        pawns = list(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Pawn))
        if not any(isinstance(p, unreal.BHCharacter) for p in pawns):
            continue
        blocks = {o.get_actor_label(): o for o in
                  unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor)
                  if o.get_actor_label() in GROUPS}
        if blocks.keys() != GROUPS.keys():
            raise RuntimeError("Missing Comms cover in " + world.get_name())
        count = 0
        for label, blocker in blocks.items():
            if not blocker.static_mesh_component.get_editor_property("hidden_in_game"):
                raise RuntimeError("Exposed " + label)
            centre, radius = blocker.get_actor_bounds(True)
            for height in (28, 93, 160):
                for x, y in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    edge = unreal.Vector(centre.x + x * radius.x, centre.y + y * radius.y, height)
                    step = unreal.Vector(x * 20, y * 20, 0)
                    hit = unreal.SystemLibrary.line_trace_single(
                        world, edge + step, edge - step, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                        True, pawns, unreal.DrawDebugTrace.NONE)
                    if routes._hit_actor(hit) != blocker or (hit.to_tuple()[5] - edge).length() > 1.0:
                        raise RuntimeError(f"Check {label} at {height} cm on ({x}, {y})")
                    count += 1
        hits.append(count)
    if not hits or any(n != 48 for n in hits):
        raise RuntimeError("Wait for First Light")
    return hits

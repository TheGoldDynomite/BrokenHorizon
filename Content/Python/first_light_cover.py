"""Collision for First Light's local Fab placements. No source asset edits.

Fresh dressing calls configure(). On a level already dressed before this
change, run preview(original_backup), check it in PIE, then save_preview().
"""
from datetime import datetime, timezone
from hashlib import sha256
import json
from pathlib import Path
import shutil

import unreal

from import_first_light_fab import require_clean_editor


# Low, freestanding objects need a pawn hull and a navigation footprint.
GROUND = frozenset("""
    StoresDrum StoresBox SpareFuel Drained Dunnage Shield_0 Shield_1
    GuardL GuardR AdminL AdminR OfficeDrum OfficeDrumB OfficeStock
    SecurityL SecurityR Storage RallyL RallyR Freight Stores
""".split())
# These pieces sit on existing cover. Trace the actual surface without
# adding a second movement obstacle on top of a full-height blocker.
TOP = frozenset("""
    Kit Bedroll OfficeCase CornerSacks_-1 CornerSacks_1 CommsHessian
    EastCases EastBag Sacks_-1 Sacks_1
""".split())
SOLIDS = GROUND | TOP


def configure(name, actor):
    if name not in SOLIDS:
        return
    component = actor.static_mesh_component
    actor.set_actor_enable_collision(True)
    if name in GROUND:
        component.set_collision_profile_name("BlockAll")
        component.set_editor_property("can_ever_affect_navigation", True)
    else:
        component.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
        component.set_collision_object_type(unreal.CollisionChannel.ECC_WORLD_STATIC)
        component.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)
        component.set_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY,
                                                    unreal.CollisionResponseType.ECR_BLOCK)
    component.set_editor_property("generate_overlap_events", False)


def matches(name, actor, legacy=False):
    c = actor.static_mesh_component
    enabled = c.get_collision_enabled()
    navigation = c.get_editor_property("can_ever_affect_navigation")
    if c.get_editor_property("generate_overlap_events"):
        return False
    if legacy or name not in SOLIDS:
        return (not actor.get_actor_enable_collision() and not navigation
                and enabled == unreal.CollisionEnabled.NO_COLLISION)
    channel, response = unreal.CollisionChannel, unreal.CollisionResponseType
    if (not actor.get_actor_enable_collision() or c.get_collision_object_type() != channel.ECC_WORLD_STATIC
            or c.get_collision_response_to_channel(channel.ECC_VISIBILITY) != response.ECR_BLOCK):
        return False
    if name in TOP:
        return (not navigation and enabled == unreal.CollisionEnabled.QUERY_ONLY
                and all(c.get_collision_response_to_channel(test) == response.ECR_IGNORE
                        for test in (channel.ECC_PAWN, channel.ECC_CAMERA, channel.ECC_VEHICLE)))
    return (navigation and str(c.get_collision_profile_name()) == "BlockAll"
            and enabled == unreal.CollisionEnabled.QUERY_AND_PHYSICS
            and c.get_collision_response_to_channel(channel.ECC_PAWN) == response.ECR_BLOCK)


def check_hulls(placements):
    """StaticMeshEditorSubsystem reads must run outside PIE. Play uses capsule sweeps."""
    sm = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for name in sorted(GROUND):
        mesh = placements["FL_Fab_" + name].static_mesh_component.static_mesh
        if sm.get_convex_collision_count(mesh) + sm.get_simple_collision_count(mesh) <= 0:
            raise RuntimeError("No pawn collision shape on " + name)


def _state():
    import first_light_drops as gear
    state = gear._snapshot()
    state["supplies"] = gear.inspect()
    editable = {"FL_Fab_" + name for name in SOLIDS}
    for item in state["actors"].values():
        if item["label"] in editable:
            for key in ("collision", "channels", "profile", "navigation"):
                del item[key]
    return state


def preview(original_backup):
    """Back up a fully dressed map with the two supply references, then upgrade only its cover."""
    import dress_first_light_fab as level
    require_clean_editor()
    level.inspect(original_backup, legacy_cover=True, legacy_comms=True)
    table = {a.get_actor_label(): a for a in level.actors() if a.actor_has_tag(level.TAG)}
    changes = {name: table["FL_Fab_" + name] for name in sorted(SOLIDS)}
    state = _state()
    folder = level.SAVED / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    folder.mkdir(parents=True, exist_ok=False)
    backup = Path(shutil.copy2(level.FILE, folder / level.FILE.name))
    digest = sha256(backup.read_bytes()).hexdigest()
    level.check(digest == sha256(level.FILE.read_bytes()).hexdigest(), "Map backup mismatch")
    before = {"hash": digest, "state": state, "original": str(Path(original_backup).resolve())}
    (folder / "cover-before.json").write_text(json.dumps(before), encoding="utf-8")
    unreal.log("First Light cover backup " + str(folder))
    with unreal.ScopedEditorTransaction("Fit existing collision on First Light cover"):
        for name, actor in changes.items():
            actor.modify()
            actor.static_mesh_component.modify()
            configure(name, actor)
    level.check(_state() == state, "Unrelated actor or equipment change")
    return {"folder": str(folder), "map": level.inspect(original_backup, legacy_comms=True), "hash": digest}


def save_preview(directory):
    import dress_first_light_fab as level
    folder = Path(directory).resolve()
    level.check(folder.parent == level.SAVED.resolve(), "Unexpected backup directory")
    before = json.loads((folder / "cover-before.json").read_text(encoding="utf-8"))
    level.check(before["hash"] == sha256(level.FILE.read_bytes()).hexdigest() ==
                sha256((folder / level.FILE.name).read_bytes()).hexdigest(), "Map or backup changed")
    level.inspect(before["original"], legacy_comms=True)
    level.check(_state() == before["state"], "Unrelated actor or equipment change")
    level.check(not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
                and [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()] == [level.MAP],
                "Expected only First Light to be dirty")
    level.check(unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level(), "Map save failed")
    report = {"ground": len(GROUND), "top": len(TOP), "prior": before["hash"],
              "saved": sha256(level.FILE.read_bytes()).hexdigest()}
    level.check(report["prior"] != report["saved"], "No map change")
    (folder / "cover-saved.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report

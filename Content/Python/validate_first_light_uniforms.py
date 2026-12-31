"""Read-only appearance check for the two clients in a First Light defense."""

import unreal
import first_light_uniforms as placed


def _placed(soldier):
    return any(soldier.actor_has_tag(name) for name in (
        "BH_Auto_FirstLight", "BH_Auto_Cover_v014", "BH_Auto_AttackA_Garrison",
        "BH_Auto_DefenseA_Garrison"))


def _measure(component):
    return tuple(round(value, 2) for attribute in ("relative_location", "relative_rotation", "relative_scale3d")
                 for value in component.get_editor_property(attribute).to_tuple())


def _view(soldier, dedicated, friendly, grip):
    name = soldier.get_name()
    parts = soldier.get_components_by_class(unreal.SkeletalMeshComponent)
    body = soldier.mesh
    if dedicated:
        placed.require(parts == [body] and not body.get_editor_property("hidden_in_game"),
                       "Dedicated server gained visual parts on " + name)
        return

    placed.require(len(parts) == 3 and body.get_editor_property("hidden_in_game")
                   and body.get_editor_property("visibility_based_anim_tick_option") == placed.POSE,
                   "Check animation source on " + name)
    for tag, path in (("BH_FL_FieldUniform", placed.PARTNER if friendly else placed.UNIFORM),
                      ("BH_FL_FieldRifle", placed.RIFLE)):
        found = [component for component in parts if component.component_has_tag(tag)]
        placed.require(len(found) == 1, "Missing or duplicate " + tag + " on " + name)
        part = found[0]
        asset = part.get_skeletal_mesh_asset()
        placed.require(asset and asset.get_path_name().split(".")[0] == path and part.get_attach_parent() == body
                       and not part.get_editor_property("hidden_in_game") and part.get_editor_property("visible")
                       and part.get_collision_enabled() == placed.NONE
                       and not part.get_editor_property("generate_overlap_events")
                       and not part.get_editor_property("can_ever_affect_navigation")
                       and not part.get_editor_property("replicates"), "Check " + tag + " on " + name)
        if tag == "BH_FL_FieldUniform":
            placed.require(part.get_editor_property("leader_pose_component") == body, "Bad pose source on " + name)
        else:
            placed.require(str(part.get_attach_socket_name()) == "HandGrip_R" and _measure(part) == grip,
                           "Check grip on " + name)
    for part in soldier.get_components_by_class(unreal.StaticMeshComponent):
        if part.get_name() in placed.GEAR:
            placed.require(part.get_editor_property("hidden_in_game"), "Placeholder gear visible on " + name)


def validate():
    """Run during the Korona counterattack with two local PIE players."""
    views = 0
    results = []
    for world in unreal.EditorLevelLibrary.get_pie_worlds(True):
        pawns = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.BHCharacter)
        if not pawns:
            continue
        placed.require(world.get_name().endswith("L_FirstLight_Graybox"), "Expected First Light")
        dedicated = not any(pawn.is_locally_controlled() for pawn in pawns)
        views += int(not dedicated)
        soldiers = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.BHEnemySoldier)
        grips = [_measure(part) for soldier in soldiers if _placed(soldier)
                 for part in soldier.get_components_by_class(unreal.SkeletalMeshComponent)
                 if part.component_has_tag("BH_FL_Rifle")]
        placed.require(grips and len(set(grips)) == 1, "Check the fitted guard rifles")
        allies = enemies = 0
        for soldier in soldiers:
            if _placed(soldier) or soldier.get_editor_property("hidden"):
                continue
            friendly = soldier.get_combat_faction() == unreal.BHCombatFaction.FRIENDLY
            _view(soldier, dedicated, friendly, grips[0])
            allies += int(friendly)
            enemies += int(not friendly)
        placed.require(allies and enemies, "Check while both sides of a wave are present")
        results.append(("server" if dedicated else "view", allies, enemies))
    placed.require(views == 2 and len(results) in (2, 3), "Expected two rendered PIE views")
    placed.require(len({row[1:] for row in results}) == 1, "Worlds disagree on defense forces")
    return results

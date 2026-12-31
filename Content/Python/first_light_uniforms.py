"""Optional First Light appearance for the two players and eight placed Korona hostiles.

Add two noncolliding presentation components per *level instance*. The
character's mesh drives animation, hit tests, physics, death and recovery.
Do not modify the class, skeleton, weapon or imported character packages.
"""
import unreal
import first_light_rifle as equipment


UNIFORM = "/Game/Modern_Insurgent_7/Mesh/SK_Insurgent_P7_Skin2"
PARTNER = "/Game/Modern_Insurgent_7/Mesh/SK_Insurgent_P7_Skin3"
RIFLE = "/Game/InfimaGames/FreeFPSTemplate/Art/AssaultRifle/Meshes/SK_AssaultRifle"
NAMES = {f"FL_Guard_{i:02}" for i in range(1, 4)} | {f"FL_AttackA_Garrison_{i:02}" for i in range(1, 6)}
GEAR = ("EnemyHelmetMesh", "EnemyRadioMesh", "EnemyPlateMesh")
SUB = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
DATA = unreal.SubobjectDataBlueprintFunctionLibrary
POSE = unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES
NONE = unreal.CollisionEnabled.NO_COLLISION


def require(ok, reason):
    if not ok:
        raise RuntimeError(reason)


def guard_list(actors):
    result = [a for a in actors if a.get_actor_label() in NAMES]
    require(len(result) == len(NAMES) and {a.get_actor_label() for a in result} == NAMES, "Check Korona guards")
    for guard in result:
        require(isinstance(guard, unreal.BHEnemySoldier)
                and any(guard.actor_has_tag(t) for t in ("BH_Auto_FirstLight", "BH_Auto_Cover_v014",
                                                        "BH_Auto_AttackA_Garrison"))
                and guard.mesh.get_skeletal_mesh_asset().get_name() == "SKM_FirstLight_EnemyPlaceholder"
                and guard.mesh.does_socket_exist("HandGrip_R"), "Custom guard " + guard.get_actor_label())
    return result


def partner(actors, assets, apply):
    starts = [a for a in actors if isinstance(a, unreal.PlayerStart) and a.actor_has_tag("BH_Auto_FirstLight")]
    require(len(starts) == 1 and starts[0].get_actor_label() == "FL_PlayerStart", "Check the First Light start")
    start = starts[0]
    kind = unreal.BHSquadmateAppearanceComponent
    if apply:
        require(not start.get_components_by_class(kind), "Preserving the current squadmate outfit")
        start.modify()
        handles = SUB.k2_gather_subobject_data_for_instance(start)
        parent = next(h for h in handles if DATA.get_object(DATA.get_data(h)) == start)
        options = unreal.AddNewSubobjectParams(parent_handle=parent, new_class=kind)
        handle, err = SUB.add_new_subobject(options)
        ref = DATA.get_object(DATA.get_data(handle))
        require(ref and ref.get_owner() == start, "Could not attach the uniform reference " + str(err))
        ref.modify()
        ref.set_editor_property("uniform", assets[PARTNER])
        for field, path in equipment.REFERENCES.items():
            ref.set_editor_property(field, assets[path])
    references = start.get_components_by_class(kind)
    require(len(references) == 1 and references[0].get_editor_property("uniform") == assets[PARTNER],
            "Check the squadmate uniform reference on FL_PlayerStart")
    ref = references[0]
    for field, path in equipment.REFERENCES.items():
        require(ref.get_editor_property(field) == assets[path], "Check FL_PlayerStart " + field)


def part(guard, name, asset, socket="None"):
    leader = guard.mesh
    handles = SUB.k2_gather_subobject_data_for_instance(guard)
    parent = next(h for h in handles if DATA.get_object(DATA.get_data(h)) == leader)
    options = unreal.AddNewSubobjectParams(parent_handle=parent, new_class=unreal.SkeletalMeshComponent,
                                          conform_transform_to_parent=True)
    handle, err = SUB.add_new_subobject(options)
    comp = DATA.get_object(DATA.get_data(handle))
    require(comp and comp.get_owner() == guard, "Could not attach " + name + " " + str(err))
    comp.modify()
    comp.set_editor_property("component_tags", [unreal.Name(name)])
    comp.set_collision_profile_name("NoCollision")
    comp.set_collision_enabled(NONE)
    comp.set_editor_property("can_ever_affect_navigation", False)
    comp.set_editor_property("generate_overlap_events", False)
    comp.set_editor_property("cast_shadow", True)
    comp.set_skeletal_mesh_asset(asset)
    snap = unreal.AttachmentRule.SNAP_TO_TARGET
    require(comp.attach_to_component(leader, socket, snap, snap, snap, False), "Could not fit " + name)
    return comp


def equip(guard, assets):
    require(len(guard.get_components_by_class(unreal.SkeletalMeshComponent)) == 1,
            "Preserving existing components on " + guard.get_name())
    guard.modify()
    body = part(guard, "BH_FL_Uniform", assets[UNIFORM])
    leader = guard.mesh
    require(all(leader.get_bone_index(body.get_bone_name(i)) >= 0 for i in range(body.get_num_bones())),
            "Uniform skeleton differs from the animated character")
    body.set_leader_pose_component(leader, True)
    # Relative to the supplied animation's grip, with the rifle pointing along its local Y axis.
    rifle = part(guard, "BH_FL_Rifle", assets[RIFLE], "HandGrip_R")
    rifle.set_relative_location_and_rotation(unreal.Vector(-.74, 1.26, 3.44),
                                             unreal.Rotator(roll=16.51, pitch=13.65, yaw=4.81), False, True)
    leader.modify()
    leader.set_editor_property("visibility_based_anim_tick_option", POSE)
    leader.set_hidden_in_game(True, False)
    for comp in guard.get_components_by_class(unreal.StaticMeshComponent):
        if comp.get_name() in GEAR:
            comp.modify()
            comp.set_hidden_in_game(True, False)


def inspect(guard, assets):
    leader = guard.mesh
    parts = guard.get_components_by_class(unreal.SkeletalMeshComponent)
    require(len(parts) == 3 and leader.get_editor_property("hidden_in_game")
            and leader.get_editor_property("visibility_based_anim_tick_option") == POSE,
            "Invalid animation driver " + guard.get_name())
    for role, path in (("BH_FL_Uniform", UNIFORM), ("BH_FL_Rifle", RIFLE)):
        found = [c for c in parts if c.component_has_tag(role)]
        require(len(found) == 1, "Missing " + role)
        c = found[0]
        require(c.get_attach_parent() == leader and c.get_skeletal_mesh_asset() == assets[path]
                and c.get_collision_enabled() == NONE and not c.get_editor_property("can_ever_affect_navigation")
                and not c.get_editor_property("generate_overlap_events") and not c.get_editor_property("hidden_in_game"),
                "Check " + role + " on " + guard.get_name())
        if path == UNIFORM:
            require(c.get_editor_property("leader_pose_component") == leader, "Missing animation source")
        else:
            require(str(c.get_attach_socket_name()) == "HandGrip_R", "Missing rifle grip")

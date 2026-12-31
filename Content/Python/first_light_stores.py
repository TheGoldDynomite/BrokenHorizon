"""First Light field equipment. Bind the artists' supplied maps and use their original geometry.

Run prepare() once in a clean UE 5.9 editor after importing the Fab sources.
The fitted scene references local copies. Never change the publisher packages.
"""
import unreal as ue

import first_light_rifle as gear
import first_light_scenery as scene
from import_first_light_fab import require_clean_editor


DIR = gear.DIR
HELMET = "/Game/Mesh/SM_MICH_High_Cut"
RANGER = "/Game/Material_Inst/MI_Helmet_MICH_High_Cut_Ranger"
RADIO = "/Game/Fab/Military_Radio_-_Game_Ready/Military_Radio"
PLATE = "/Game/Fab/Armor_plates/armorplate_front"
RADIO_MAPS = {role: RADIO.rsplit("/", 1)[0] + "/T_Military_Radio_" + suffix
              for role, suffix in (("BaseColor", "BaseColor"), ("Normal", "Normal"), ("MetallicRoughness", "ORM"))}
PLATE_MAPS = {"Base_color": "BASE_COLOR", "Normal_DirectX": "NORMAL", "Mixed_AO": "AMBIENT_OCCLUSION",
              "Roughness": "ROUGHNESS", "Metallic": "METALLIC"}
CHEST = scene.scan("Military_Trenches_Storage_Box_Metal_Rusted_vlqjdbr", "SM_")
CABINET_SOURCE = scene.scan("Industrial_Railway_Station_Electrical_Metal_Medium_03_ybqiech", "SM_")
CABINET = DIR + "SM_FL_Switchgear"
CABINET_MAT = DIR + "MI_FL_Switchgear"
AUXILIARY = {
    "Locker": scene.scan("Rusty_Metal_Cabinet_vjhledeaw"),
    "Isolator": scene.scan("Industrial_Railway_Station_Electrical_Metal_Medium_01_xmupail", "SM_"),
}
LOCKER, ISOLATOR = DIR + "SM_FL_Locker", DIR + "SM_FL_Isolator"
REFERENCES = {
    "supply_case": scene.CASE, "covered_crate": scene.STOCK,
    "rusted_case": DIR + "SM_FL_RustedCase",
    "field_helmet": DIR + "SM_FL_HighCut", "armor_plate": DIR + "SM_FL_Plate", "field_radio": DIR + "SM_FL_Radio",
}
MATERIALS = {"field_helmet": RANGER, "armor_plate": DIR + "M_FL_Plate", "field_radio": DIR + "MI_FL_Radio",
             "rusted_case": DIR + "MI_FL_RustedCase"}
SIZES = {"field_helmet": (23, 29, 29), "armor_plate": (33, 5.4, 46), "field_radio": (22, 24, 8),
         "supply_case": (68, 62, 26), "covered_crate": (83, 66, 77), "rusted_case": (35, 9, 17)}
MASKS = {key: DIR + "T_FL_Plate_" + key for key in ("Mixed_AO", "Roughness", "Metallic")}
LIB, EDIT, require = gear.LIB, gear.EDIT, gear.require


def _plate():
    # Fab's FBX contains two skinned versions. Copy only the intact plate in
    # its bind pose, preserving the LOD0 triangles, tangents and UVs.
    source = LIB.load_asset(PLATE)
    mesh, result = ue.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        source, ue.DynamicMesh(), ue.GeometryScriptCopyMeshFromAssetOptions(), ue.GeometryScriptMeshReadLOD())
    require(result == ue.GeometryScriptOutcomePins.SUCCESS and mesh.get_triangle_count() == 716,
            "Check the intact Barnus plate import")
    options = ue.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.set_editor_property("enable_collision", False)
    plate, result = ue.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(
        mesh, REFERENCES["armor_plate"], options)
    require(result == ue.GeometryScriptOutcomePins.SUCCESS and plate, "Could not copy the intact plate")

    mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_FL_Plate", DIR.rstrip("/"), ue.Material, ue.MaterialFactoryNew())
    require(mat, "Could not create plate material")
    for i, (name, pin) in enumerate(PLATE_MAPS.items()):
        path = PLATE + "_" + name
        tex = LIB.load_asset(path)
        if name in MASKS:
            tex = LIB.duplicate_asset(path, MASKS[name])
            require(tex, "Failed to copy " + path)
            tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
            gear.store(tex)
        node = EDIT.create_material_expression(mat, ue.MaterialExpressionTextureSample, -520, -440 + 280 * i)
        node.set_editor_property("texture", tex)
        kind = "MASKS" if name in MASKS else "NORMAL" if pin == "NORMAL" else "COLOR"
        node.set_editor_property("sampler_type", getattr(ue.MaterialSamplerType, "SAMPLERTYPE_" + kind))
        require(EDIT.connect_material_property(node, "R" if name in MASKS else "RGB",
                                               getattr(ue.MaterialProperty, "MP_" + pin)), "Check " + name)
    EDIT.recompile_material(mat)
    require(not EDIT.get_material_error_expressions(mat), "Check plate shader")
    gear.store(mat)
    slot = ue.StaticMaterial()
    slot.set_editor_property("material_interface", mat)
    slot.set_editor_property("material_slot_name", "Intact")
    plate.set_editor_property("static_materials", [slot])
    gear.store(plate)


def _radio_colour_maps():
    # Imported texture dimensions can still be zero during asynchronous compilation.
    # Always cap local copies, regardless of which mip was resident on first load.
    inputs = {}
    for name in ("BaseColor", "Normal"):
        tex = LIB.duplicate_asset(RADIO_MAPS[name], DIR + "T_FL_Radio_" + name)
        require(tex, "Check local copy of radio " + name)
        tex.set_editor_property("max_texture_size", 2048)
        gear.store(tex)
        inputs[name + "Texture"] = tex
    return inputs


def scan_copy(source, model, material):
    """Copy a stock scan and enable Nanite on just its local material instance."""
    require(LIB.does_asset_exist(source), "Import " + source)
    require(not any(LIB.does_asset_exist(p) for p in (material, model)), "Preserving " + model)
    base = LIB.load_asset(source)
    parent = base.get_material(0)
    require(parent.get_base_material().get_path_name().split(".")[0] in
            ("/Game/Fab/Materials/Standard/M_MS_Base", "/Game/Fab/Materials/Standard/M_MS_Base_Fuzz"),
            "Check Fab shader")
    mat = LIB.duplicate_asset(parent.get_path_name().split(".")[0], material)
    require(mat, "Check material copy " + material)
    usage = ue.MaterialUsage.MATUSAGE_NANITE
    EDIT.set_material_usage_override(mat, usage, True, True)
    EDIT.update_material_instance(mat)
    require(EDIT.has_material_usage(mat, usage), "Check Nanite on " + model)
    gear.store(mat)
    local = LIB.duplicate_asset(source, model)
    require(local, "Check copy of " + source)
    local.set_material(0, mat)
    gear.store(local)
    return local


def prepare():
    require_clean_editor()
    sources = [HELMET, RANGER, RADIO, PLATE, CHEST, CABINET_SOURCE, DIR + "M_FL_Equipment", *RADIO_MAPS.values()]
    sources.extend(AUXILIARY.values())
    sources.extend(PLATE + "_" + name for name in PLATE_MAPS)
    for path in sources:
        require(LIB.does_asset_exist(path), "Missing publisher asset " + path)
    copies = [*MASKS.values(), MATERIALS["armor_plate"], MATERIALS["field_radio"], MATERIALS["rusted_case"]]
    copies.extend((CABINET, CABINET_MAT))
    copies.extend(DIR + prefix + key for key in AUXILIARY for prefix in ("SM_FL_", "MI_FL_"))
    copies.extend(REFERENCES[key] for key in MATERIALS)
    copies.extend(DIR + "T_FL_Radio_" + name for name in RADIO_MAPS)
    for path in copies:
        require(not LIB.does_asset_exist(path), "Preserving existing asset " + path)
    scan_copy(CHEST, REFERENCES["rusted_case"], MATERIALS["rusted_case"])
    scan_copy(CABINET_SOURCE, CABINET, CABINET_MAT)
    for key, path in AUXILIARY.items():
        scan_copy(path, DIR + "SM_FL_" + key, DIR + "MI_FL_" + key)
    _plate()
    inputs = _radio_colour_maps()
    inputs.update(gear.textures("Radio", {"MetallicRoughness": RADIO_MAPS["MetallicRoughness"]}))
    gear.bind("Radio", LIB.load_asset(DIR + "M_FL_Equipment"), inputs)
    for name, source in (("field_helmet", HELMET), ("field_radio", RADIO)):
        item = LIB.duplicate_asset(source, REFERENCES[name])
        require(item and len(item.get_editor_property("static_materials")) == 1, "Check " + name)
        item.set_material(0, LIB.load_asset(MATERIALS[name]))
        gear.store(item)
    return list(models())


def models():
    result = {}
    for name, path in REFERENCES.items():
        mesh = LIB.load_asset(path)
        require(isinstance(mesh, ue.StaticMesh), "Missing store mesh " + path)
        dims = mesh.get_bounds().box_extent.to_tuple()
        require(all(abs(d * 2 - cm) < 1.5 for d, cm in zip(dims, SIZES[name])), "Check units on " + name)
        mat = mesh.get_material(0)
        require(mat and (name not in MATERIALS or mat == LIB.load_asset(MATERIALS[name])),
                "Check material on " + name)
        if name == "rusted_case":
            require(EDIT.has_material_usage(mat, ue.MaterialUsage.MATUSAGE_NANITE), "Check case material")
        if name == "field_radio":
            for key in (*RADIO_MAPS, "Occlusion"):
                role = "MetallicRoughness" if key == "Occlusion" else key
                expected = LIB.load_asset(DIR + "T_FL_Radio_" + role)
                require(expected and EDIT.get_material_instance_texture_parameter_value(mat, key + "Texture") == expected
                        and EDIT.get_material_instance_static_switch_parameter_value(mat, "bHas" + key + "Texture"),
                        "Disconnected radio map " + key)
        result[name] = mesh
    return result


def kit(apply=False):
    import first_light_drops as supplies
    component = supplies._kit()
    if apply:
        require(all(not component.get_editor_property(name) for name in REFERENCES), "Preserving custom stores")
        component.modify()
    for name, asset in models().items():
        if apply:
            component.set_editor_property(name, asset)
        require(component.get_editor_property(name) == asset, "Check PlayerStart > " + name)
    return len(REFERENCES)


def restore_first_light_defaults(world, apply=False):
    """Restore only known stale overrides on the two placed First Light supplies."""
    rows = [s for s in ue.GameplayStatics.get_all_actors_of_class(world, ue.BHSupplyBase)
            if str(s.get_persistence_id()) in ("FirstLightHelmetSupply", "FirstLightMedicalSupply")]
    require(len(rows) == 2 and len({str(s.get_persistence_id()) for s in rows}) == 2, "Check fixed supplies")
    fixes = []
    for actor in rows:
        defaults = ue.get_default_object(actor.get_class())
        helmet = str(actor.get_persistence_id()) == "FirstLightHelmetSupply"
        keys = ("helmet_durability_amount", "body_armor_durability_amount", "interaction_text") if helmet else (
            "medkit_amount", "field_dressing_amount", "heal_amount", "interaction_text")
        def values(obj):
            return tuple(obj.get_editor_property(k) if k != "interaction_text" else str(obj.get_editor_property(k))
                         for k in keys)
        expected = (45, 0, "Replace Helmet") if helmet else (1, 2, 0, "Restock Medical Supplies")
        legacy = (0, 50, "Install Armor Plate") if helmet else (1, 2, 0, "Apply Field Dressing")
        require(not actor.is_runtime_supply() and values(defaults) == expected and values(actor) in (legacy, expected),
                "Preserve custom supply " + actor.get_name())
        if values(actor) == legacy:
            fixes.append((actor, keys if helmet else ("interaction_text",)))
    require(apply or not fixes, "First Light has outdated placed supply settings")
    for actor, keys in fixes:
        actor.modify()
        defaults = ue.get_default_object(actor.get_class())
        for key in keys:
            actor.set_editor_property(key, defaults.get_editor_property(key))
            require(str(actor.get_editor_property(key)) == str(defaults.get_editor_property(key)), "Check " + key)
    return [a.get_name() for a, _ in fixes]


def validate_supply_settings(world):
    """Check both the original map in play and the current dressed level."""
    restore_first_light_defaults(world)
    supplies = [a for a in ue.GameplayStatics.get_all_actors_of_class(world, ue.BHSupplyBase)
                if str(a.get_persistence_id()) in ("FirstLightAmmoSupply", "FirstLightArmorPlateSupply")]
    require(len(supplies) == len({str(a.get_persistence_id()) for a in supplies}) == 2, "Missing ammunition or vest")
    for actor in supplies:
        if str(actor.get_persistence_id()) == "FirstLightAmmoSupply":
            require(actor.get_editor_property("reserve_ammo_amount") == 30, "Check ammunition")
        else:
            require(actor.get_editor_property("helmet_durability_amount") == 0 and
                    actor.get_editor_property("body_armor_durability_amount") == 50, "Check vest")
    return True


def validate_play(player_count=2):
    """Verify dressed stores after replication, including replaced and spent supplies."""
    import first_light_drops as drops
    import dress_first_light_fab as level
    cache = "FirstLightMissionCache01"
    models_by_id = {
        "FirstLightAmmoSupply": ["covered_crate", "supply_case", "ammunition_tin", "rusted_case"],
        "FirstLightMedicalSupply": ["covered_crate", "supply_case", "medical_pouch", "medical_pouch"],
        "FirstLightArmorPlateSupply": ["supply_case"] * 3 + ["armor_plate"],
        "FirstLightHelmetSupply": ["covered_crate", "field_helmet"],
        cache: ["covered_crate", "supply_case", "rusted_case", "field_radio"],
    }
    paths = dict(REFERENCES, **{key: item[0] for key, item in drops.ITEMS.items()})
    worlds = []
    for world in ue.EditorLevelLibrary.get_pie_worlds(True):
        players = ue.GameplayStatics.get_all_actors_of_class(world, ue.BHCharacter)
        if not players:
            continue
        require(world.get_name().endswith("L_FirstLight_Graybox"), "Expected First Light")
        validate_supply_settings(world)
        view = any(p.is_locally_controlled() for p in players)
        authority = any(p.has_authority() for p in players)
        items = list(ue.GameplayStatics.get_all_actors_of_class(world, ue.BHSupplyBase))
        items.extend(ue.GameplayStatics.get_all_actors_of_class(world, ue.BHMissionItemContainer))
        state = {}
        for actor in items:
            key = str(actor.get_persistence_id())
            if key not in models_by_id:
                continue
            require(key not in state, "Duplicate " + key)
            parts = actor.get_components_by_class(ue.StaticMeshComponent)
            name = "ContainerMesh" if key == cache else "SupplyMesh"
            body = next((p for p in parts if p.get_name() == name), None)
            spent = key != cache and actor.is_consumed()
            mode = ue.CollisionEnabled.NO_COLLISION if spent else ue.CollisionEnabled.QUERY_ONLY
            require(body and body.get_collision_enabled() == mode and
                    body.get_collision_response_to_channel(ue.CollisionChannel.ECC_VISIBILITY) ==
                    ue.CollisionResponseType.ECR_BLOCK and
                    body.get_collision_response_to_channel(ue.CollisionChannel.ECC_PAWN) ==
                    ue.CollisionResponseType.ECR_IGNORE and
                    bool(actor.get_editor_property("hidden")) == spent, "Check target " + key)
            state[key] = str(actor.get_stored_mission_item_id()) if key == cache else spent
            if key == cache:
                label = str(actor.get_component_by_class(ue.TextRenderComponent).get_editor_property("text"))
                prompt = str(actor.get_interaction_text())
                full = state[key] == "RedKeycard"
                require(label.endswith("RED CARD" if full else "EMPTY") and
                        ("take red keycard" if full else "store red keycard") in prompt
                        and "RedKeycard" not in label + prompt, "Check card cache prompt")
            models = [p for p in parts if p.component_has_tag("BH_FL_StoreModel")]
            if not view:
                require(not models, "Dedicated host built cosmetic store models")
                continue
            require(body.component_has_tag("BH_FL_StoreTarget") and body.get_editor_property("hidden_in_game")
                    and len(models) + 1 == len(parts), "Visible stock mesh " + key)
            require(sorted(level.package(m.static_mesh) for m in models) ==
                    sorted(paths[n] for n in models_by_id[key]), "Unexpected parts on " + key)
            intervals = []
            for m in models:
                require(m.get_attach_parent() == body and m.get_owner() == actor and
                        m.get_collision_enabled() == ue.CollisionEnabled.NO_COLLISION and
                        not any(m.get_editor_property(k) for k in
                                ("can_ever_affect_navigation", "generate_overlap_events", "replicates", "hidden_in_game"))
                        and m.get_editor_property("visible") and m.get_material(0) == m.static_mesh.get_material(0),
                        "Unexpected collision, visibility or ownership " + key)
                centre, half, _ = ue.SystemLibrary.get_component_bounds(m)
                intervals.append((centre.z - half.z, centre.z + half.z))
            require(abs(min(intervals)[0] - 7) < .5, "Check floor " + key)
            top = 7.0
            for low, high in sorted(intervals):
                require(low <= top + 1.0, "Floating part on " + key)
                top = max(top, high)
        require(state.keys() == models_by_id.keys(), "Wait for all stores")
        worlds.append((authority, view, state))
    require(sum(a for a, _, _ in worlds) == 1 and sum(v for _, v, _ in worlds) == player_count,
            "Expected one server and the requested local views")
    require(all(row[2] == worlds[0][2] for row in worlds), "Store state has not converged")
    return {"worlds": len(worlds), "views": player_count, "models_per_view": sum(map(len, models_by_id.values())),
            "state": worlds[0][2]}

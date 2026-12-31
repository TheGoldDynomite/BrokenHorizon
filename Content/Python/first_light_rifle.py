"""Wire EmKay's FBX and Karnaval's optic to the supplied PBR maps in UE 5.9.

Keep the imported files intact. The local copies use Epic's glTF shader,
with its existing surface switches and the two artists' original textures.
"""
import unreal as ue
from import_first_light_fab import ROOT, require_clean_editor

LIB = ue.EditorAssetLibrary
EDIT = ue.MaterialEditingLibrary
DIR = ROOT + "/Equipment/"
M4 = "/Game/Fab/FREE_M4_Assault_Rifle_-_Game_Ready_Rigged_PBR/"
SIGHT = "/Game/Fab/Holographic_Sight/"
RIFLE = M4 + "SK_AR_M4"
OPTIC = SIGHT + "holographicpacked"
LOCAL_RIFLE = DIR + "SK_FL_EmKay"
LOCAL_SIGHT = DIR + "SM_FL_Karnaval"
MOTION = "/Game/InfimaGames/FreeFPSTemplate/Art/AssaultRifle/Animations/A_FP_WEP_AssaultRifle_"
FIRE = MOTION + "Fire"
RELOAD = MOTION + "Reload"
REFERENCES = {"rifle": LOCAL_RIFLE, "optic": LOCAL_SIGHT, "fire_motion": FIRE, "reload_motion": RELOAD}
MASK = "/InterchangeAssets/gltf/MaterialInstances/MI_Default_Mask_DS"
PARTS = ("Rear", "Front", "Magazine", "Optic", "Reticle")
PARENT = "/InterchangeAssets/gltf/Substrate/M_GLTF"
MATS = [DIR + "MI_FL_" + name for name in PARTS]


def require(ok, reason):
    if not ok:
        raise RuntimeError(reason)


def store(asset):
    require(LIB.save_loaded_asset(asset, only_if_is_dirty=False), "Could not save " + asset.get_path_name())


def source_maps():
    paths = {}
    for name, group in (("Rear", "Back"), ("Front", "Front"), ("Magazine", "MagAmmo")):
        prefix = M4 + "T_M4_" + group
        paths[name] = {"BaseColor": prefix + "_BaseColor", "Normal": prefix + "_Normal_DX",
                       "MetallicRoughness": prefix + "_ORM"}
    paths["Optic"] = {"BaseColor": SIGHT + "Holographic_low_Holosight_BaseColor",
                      "MetallicRoughness": SIGHT + "Holographic_low_Holosight_OcclusionRoughnessMetallic"}
    paths["Reticle"] = {"BaseColor": SIGHT + "Holographic_low_Red_Dot_BaseColor",
                        "Emissive": SIGHT + "Holographic_low_Red_Dot_Emissive"}
    return paths


def textures(name, paths):
    inputs = {}
    for role, path in paths.items():
        texture = LIB.load_asset(path)
        if role == "MetallicRoughness" or texture.blueprint_get_size_x() > 2048:
            # Original FBX import treats the optic's packed mask as a normal.
            texture = LIB.duplicate_asset(path, DIR + "T_FL_" + name + "_" + role)
            require(texture, "Could not copy " + path)
            texture.set_editor_property("max_texture_size", 2048)
            if role == "MetallicRoughness":
                texture.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
                texture.set_editor_property("srgb", False)
            store(texture)
        inputs[role + "Texture"] = texture
        if role == "MetallicRoughness":
            inputs["OcclusionTexture"] = texture
    return inputs


def bind(name, parent, inputs):
    m = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        "MI_FL_" + name, DIR.rstrip("/"), ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    require(m, "Could not create " + name)
    EDIT.set_material_instance_parent(m, LIB.load_asset(MASK) if name in ("Optic", "Reticle") else parent)
    if name in ("Optic", "Reticle"):
        props = ue.MaterialInstanceBasePropertyOverrides()
        props.set_editor_property("override_blend_mode", True)
        props.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
        props.set_editor_property("override_two_sided", True)
        props.set_editor_property("two_sided", True)
        m.set_editor_property("base_property_overrides", props)
        if "AlphaCutoff" in [str(p) for p in EDIT.get_scalar_parameter_names(m.get_base_material())]:
            EDIT.set_material_instance_scalar_parameter_value(m, "AlphaCutoff", .42)
    if name == "Reticle":
        require(EDIT.set_material_instance_vector_parameter_value(
            m, "BaseColorFactor", ue.LinearColor(.04, .006, .003, 1.)), "No reticle control")
        require(EDIT.set_material_instance_vector_parameter_value(
            m, "EmissiveFactor", ue.LinearColor(3., .65, .40, 1.)), "No emissive control")
    for key, tex in inputs.items():
        require(EDIT.set_material_instance_static_switch_parameter_value(
            m, "bHas" + key, True, update_material_instance=False), "No switch " + key)
        require(EDIT.set_material_instance_texture_parameter_value(m, key, tex), "Missing " + key)
    EDIT.update_material_instance(m)
    for key, tex in inputs.items():
        require(EDIT.get_material_instance_texture_parameter_value(m, key) == tex and
                EDIT.get_material_instance_static_switch_parameter_value(m, "bHas" + key), "Check " + key)
    store(m)


def create():
    require_clean_editor()
    require(not LIB.does_directory_exist(DIR.rstrip("/")), "Preserving prior equipment setup")
    maps = source_maps()
    for path in [RIFLE, OPTIC, PARENT, MASK] + [p for group in maps.values() for p in group.values()]:
        require(LIB.does_asset_exist(path), "Missing source " + path)
    base = LIB.duplicate_asset(PARENT, DIR + "M_FL_Equipment")
    require(base, "Could not copy the engine glTF shader")
    EDIT.set_base_material_usage(base, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    EDIT.set_base_material_usage(base, ue.MaterialUsage.MATUSAGE_NANITE)
    EDIT.recompile_material(base)
    store(base)
    for name in PARTS:
        bind(name, base, textures(name, maps[name]))
    return prepare_models()


def prepare_models():
    require_clean_editor()
    require(not LIB.does_asset_exist(LOCAL_RIFLE) and not LIB.does_asset_exist(LOCAL_SIGHT),
            "Preserving existing equipment")
    mats = [LIB.load_asset(path) for path in MATS]
    require(all(mats), "Finish the equipment materials first")
    rifle = LIB.duplicate_asset(RIFLE, LOCAL_RIFLE)
    optic = LIB.duplicate_asset(OPTIC, LOCAL_SIGHT)
    require(rifle and optic, "Both equipment copies are required")
    slots = list(rifle.get_editor_property("materials"))
    require([str(p.get_editor_property("material_slot_name")) for p in slots] ==
            ["M_M4_Rear", "M_M4_Front", "Material_001"], "Check the imported material slots")
    for index, slot in enumerate(slots):
        slot.set_editor_property("material_interface", mats[index])
    rifle.set_editor_property("materials", slots)
    store(rifle)
    require(len(optic.get_editor_property("static_materials")) == 2, "Check the optic sections")
    optic.set_material(0, mats[3])
    optic.set_material(1, mats[4])
    store(optic)
    return check_models()


def check_models():
    rifle = LIB.load_asset(LOCAL_RIFLE)
    optic = LIB.load_asset(LOCAL_SIGHT)
    require(rifle and optic, "Missing local Fab equipment")
    mats = [s.get_editor_property("material_interface") for s in rifle.get_editor_property("materials")]
    mats.extend((optic.get_material(0), optic.get_material(1)))
    require(all(mats) and [m.get_path_name().split(".")[0] for m in mats] == MATS, "Check equipment material order")
    for material in mats:
        require(not EDIT.get_material_error_expressions(material.get_base_material()), "Shader error " + material.get_name())
    for path in [FIRE, RELOAD]:
        clip = LIB.load_asset(path)
        require(isinstance(clip, ue.AnimSequence) and
                clip.get_editor_property("additive_anim_type") == ue.AdditiveAnimationType.AAT_NONE,
                "Check the weapon-only motion " + path)
    return list(REFERENCES.values())

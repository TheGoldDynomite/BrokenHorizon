"""Build two local world-scale materials and their tints for First Light's scaled cubes."""
import unreal
from import_first_light_fab import ROOT, require_clean_editor

LIB = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary
FOLDER = ROOT + "/Finishes"


def save(asset):
    if not LIB.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Could not save " + asset.get_path_name())


def make(name, asset_type, factory):
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, asset_type, factory)
    if not asset:
        raise RuntimeError("Could not create " + name)
    return asset


def surface(group, code, tint):
    road = group == "Asphalt"
    tex = {s: LIB.load_asset(f"{ROOT}/{group}/T_{code}_2K_{s}") for s in ("B", "N", "ORM")}
    if not all(isinstance(x, unreal.Texture2D) for x in tex.values()):
        raise RuntimeError("Missing imported textures for " + group)
    # Match the supplied glTF convention, as Interchange does for the model imports.
    tex["N"].set_editor_property("flip_green_channel", True)
    tex["ORM"].set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    tex["ORM"].set_editor_property("srgb", False)
    save(tex["N"])
    save(tex["ORM"])
    material = make("M_FL_" + group, unreal.Material, unreal.MaterialFactoryNew())

    def node(kind, **props):
        expr = EDIT.create_material_expression(material, getattr(unreal, "MaterialExpression" + kind))
        for key, value in props.items():
            expr.set_editor_property(key, value)
        return expr

    def link(source, output, dest, pin):
        if not EDIT.connect_material_expressions(source, output, dest, pin):
            raise RuntimeError("Could not connect " + output + " to " + pin)

    def out(source, output, prop):
        if not EDIT.connect_material_property(source, output, getattr(unreal.MaterialProperty, "MP_" + prop)):
            raise RuntimeError("Could not connect " + prop)

    pos = node("WorldPosition")
    uv = node("Multiply", const_b=0.005)
    link(pos, "XY", uv, "A")
    if not road:
        # Axis-aligned walls use the scan's 200 cm width and 100 cm height.
        # Top surfaces keep their own planar projection instead of stretching a scanline.
        horiz = node("DotProduct")
        link(pos, "XYZ", horiz, "A")
        link(node("Constant3Vector", constant=unreal.LinearColor(.005, .005, 0, 0)), "RGB", horiz, "B")
        vert = node("Multiply", const_b=-.01)
        link(pos, "Z", vert, "A")
        side = node("AppendVector")
        link(horiz, "", side, "A")
        link(vert, "", side, "B")
        z = node("ComponentMask", r=False, g=False, b=True, a=False)
        link(node("VertexNormalWS"), "", z, "Input")
        weight = node("Abs")
        link(z, "", weight, "Input")
        blend = node("LinearInterpolate")
        link(side, "", blend, "A")
        link(uv, "", blend, "B")
        link(weight, "", blend, "Alpha")
        uv = blend
    samples = {}
    for key, sampler in (("B", "COLOR"), ("N", "NORMAL"), ("ORM", "MASKS")):
        samples[key] = node("TextureSample", texture=tex[key],
                            sampler_type=getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + sampler))
        link(uv, "", samples[key], "UVs")
    color = node("VectorParameter", parameter_name="FinishTint", default_value=unreal.LinearColor(*tint, 1))
    tinted = node("Multiply")
    link(samples["B"], "RGB", tinted, "A")
    link(color, "", tinted, "B")
    out(tinted, "", "BASE_COLOR")
    out(samples["N"], "RGB", "NORMAL")
    out(samples["ORM"], "R", "AMBIENT_OCCLUSION")
    out(samples["ORM"], "B", "METALLIC")
    rough = node("Multiply", const_b=.63 if road else .93)
    link(samples["ORM"], "G", rough, "A")
    out(rough, "", "ROUGHNESS")
    EDIT.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_NANITE)
    EDIT.layout_material_expressions(material)
    EDIT.recompile_material(material)
    save(material)
    return material


def berth_text():
    # The approach reads the front face. Do not project mirrored letters on the way home.
    mi = make("MI_FL_Berth", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    EDIT.set_material_instance_parent(mi, LIB.load_asset("/Engine/EngineMaterials/DefaultTextMaterialOpaque"))
    flags = mi.get_editor_property("base_property_overrides")
    flags.set_editor_property("override_two_sided", True)
    flags.set_editor_property("two_sided", False)
    mi.set_editor_property("base_property_overrides", flags)
    EDIT.update_material_instance(mi)
    save(mi)
    return mi


# Parameter overrides only. All texture data stays in the Fab or engine packages.
SURFACES = "/Game/Fab/Megascans/Surfaces/"
STOCK_CLOUD = "/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst"


def surface_parent(folder):
    code = folder.rsplit("_", 1)[-1]
    return f"{SURFACES}{folder}/Medium/{code}_tier_2/Materials/MI_{code}"


PROFILE = {
    "FieldCloth": (surface_parent("Fabric_Clothes_Cotton_Twill_Weave_Gray_xgbcediqx"),
                   {"Tiling": 3.0, "Min Roughness": .63, "Specular": .18}, (.28, .303, .215)),
    "CoatedMetal": (surface_parent("Painted_Metal_ub4jadtlw"),
                    {"Tiling": 1.6, "Saturation": .12, "Min Roughness": .34}, (.29, .32, .32)),
    "ServiceRoad": (surface_parent("Wet_Destroyed_Asphalt_si1odala"),
                    {"Tiling": 24, "Saturation": .72, "Min Roughness": .17}, (.82, .84, .86)),
    "Clouds": (STOCK_CLOUD, {"Cloud_GlobalCoverage": .085, "Layout_CloudGlobalScale": 62,
                             "Cloud_GlobalDensity": .008}, None),
}


def create_window_and_water():
    # Two instances of the unmodified Epic and Quixel materials. The LOD
    # variant supports a static mesh without a WaterBody or a simulation map.
    paths = {
        "Glass": ("/Game/Fab/Megascans/3D/Industrial_Abandoned_Factory_Window_Worn_01_xervfde/"
                  "Medium/SM_xervfde_tier_2/Materials/MI_xervfde"),
        "River": "/Water/Materials/WaterSurface/LODs/Water_Material_River_LOD",
    }
    if any(LIB.does_asset_exist(FOLDER + "/MI_FL_" + k) for k in paths):
        raise RuntimeError("Existing glass or water setting")
    if not all(LIB.does_asset_exist(p) for p in paths.values()):
        raise RuntimeError("Check the project Water content and the worn factory window import")
    for name, source in paths.items():
        mi = make("MI_FL_" + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        EDIT.set_material_instance_parent(mi, LIB.load_asset(source))
        if name == "Glass":
            floats = {"Brightness": .42, "Specular": .32}
            colors = {"BaseColor Tint": (.265, .38, .43, 1)}
        else:
            floats = {"Water Roughness": .155, "Default Near Normal Strength": .12,
                      "Default Distant Normal Strength": .18}
            colors = {"Water Albedo": (.19, .25, .29, .38), "Absorption": (23, 37, 43, 5)}
        for key, value in floats.items():
            if not EDIT.set_material_instance_scalar_parameter_value(mi, key, value):
                raise RuntimeError("Missing " + key)
        for key, value in colors.items():
            if not EDIT.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(*value)):
                raise RuntimeError("Missing " + key)
        EDIT.update_material_instance(mi)
        save(mi)


def create_surface_instances():
    # Called before authoring the map. Do not overwrite any pre-existing local presets.
    parents = {k: LIB.load_asset(spec[0]) for k, spec in PROFILE.items()}
    if any(not obj for obj in parents.values()):
        raise RuntimeError("Import the listed Fab materials first")
    if any(LIB.does_asset_exist(FOLDER + "/MI_FL_" + k) for k in PROFILE):
        raise RuntimeError("Existing local materials. Inspect the local pass before continuing.")
    # Enable shader permutations on the local Quixel master used by this map.
    parent = parents["FieldCloth"].get_base_material()
    if parent.get_path_name().split(".")[0] != "/Game/Fab/Materials/Standard/M_MS_Srf":
        raise RuntimeError("Unexpected Quixel material version")
    for usage in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH,
                  unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, unreal.MaterialUsage.MATUSAGE_NANITE):
        EDIT.set_base_material_usage(parent, usage)
    EDIT.recompile_material(parent)
    save(parent)
    for name, (_, settings, tint) in PROFILE.items():
        mi = make("MI_FL_" + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        EDIT.set_material_instance_parent(mi, parents[name])
        for key, value in settings.items():
            if not EDIT.set_material_instance_scalar_parameter_value(mi, key, value):
                raise RuntimeError("Missing parameter " + key)
        if tint and not EDIT.set_material_instance_vector_parameter_value(
                mi, "BaseColor Tint", unreal.LinearColor(*tint, 1)):
            raise RuntimeError("Missing BaseColor Tint on " + name)
        EDIT.update_material_instance(mi)
        save(mi)


def create_finishes():
    require_clean_editor()
    if LIB.does_directory_exist(FOLDER):
        raise RuntimeError("Refusing to overwrite " + FOLDER)
    asphalt = surface("Asphalt", "tjmnbdmcw", (.56, .62, .67))
    wall = surface("Wall", "vi4idbm", (.48, .51, .54))
    barrier = LIB.load_asset(ROOT + "/Barrier/tlirffpfa_tier_2/Materials/MI_tlirffpfa")
    if not EDIT.set_material_instance_vector_parameter_value(
            barrier, "BaseColorFactor", unreal.LinearColor(.38, .42, .46, 1)):
        raise RuntimeError("Missing glTF BaseColorFactor")
    EDIT.update_material_instance(barrier)
    save(barrier)
    for name, parent, tint in (
            ("Olive", wall, (.19, .225, .171)),
            ("Slate", wall, (.115, .164, .199)),
            ("Apron", asphalt, (.93, 1.01, 1.06))):
        mi = make("MI_FL_" + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        EDIT.set_material_instance_parent(mi, parent)
        if not EDIT.set_material_instance_vector_parameter_value(mi, "FinishTint", unreal.LinearColor(*tint, 1)):
            raise RuntimeError("Missing FinishTint on " + name)
        EDIT.update_material_instance(mi)
        save(mi)
    berth_text()
    create_surface_instances()
    create_window_and_water()
    return list(LIB.list_assets(FOLDER))


if __name__ == "__main__":
    unreal.log(str(create_finishes()))

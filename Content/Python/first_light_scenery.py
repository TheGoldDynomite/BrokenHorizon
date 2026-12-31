"""Build the original First Light hardware and distant relief as two local glTF meshes.

Coordinates are centimetres in the First Light map. The script emits its own
geometry into Saved. No Megascans data goes in the generated files.
"""
import json
import math
from pathlib import Path
from random import Random
import struct

import unreal
from import_first_light_fab import ROOT, require_clean_editor
from first_light_fab_materials import EDIT, LIB, save

FOLDER = ROOT + "/Scenery"
OUTPUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "FirstLightFab"
STEEL = (.055, .075, .082)
IRON = (.103, .119, .118)
DARK = (.016, .028, .036)
AMBER = (1., .35, .047)


class Mesh:
    def __init__(self):
        self.xyz = []
        self.colors = []
        self.uv = []
        self.indices = []

    def face(self, vertices, color):
        start = len(self.xyz)
        for x, y, z in vertices:
            self.xyz.append((x / 100, z / 100, y / 100))
            self.colors.append(color)
        self.uv.extend(((0., 0.), (1., 0.), (1., 1.), (0., 1.))[:len(vertices)])
        for i in range(1, len(vertices) - 1):
            self.indices.extend((start, start + i + 1, start + i))

    def box(self, center, size, color):
        x, y, z = center
        a, b, c = (v / 2 for v in size)
        verts = [(x + dx*a, y + dy*b, z + dz*c)
                 for dz in (-1, 1) for dx, dy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for ids in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
            self.face([verts[i] for i in ids], color)

    def glb(self, name):
        # A single mesh section with linear vertex colors, in right-handed glTF metres.
        data, views, accessors = bytearray(), [], []
        for values in (self.xyz, self.colors, self.indices, self.uv):
            points = values is not self.indices
            channels = 2 if values is self.uv else 3
            size = (4*channels if points else 4) * len(values)
            views.append({"buffer": 0, "byteOffset": len(data), "byteLength": size,
                          "target": 34962 if points else 34963})
            acc = {"bufferView": len(views) - 1, "componentType": 5126 if points else 5125,
                   "count": len(values), "type": "VEC" + str(channels) if points else "SCALAR"}
            if values is self.xyz:
                acc.update(min=list(map(min, zip(*values))), max=list(map(max, zip(*values))))
            accessors.append(acc)
            if points:
                for point in values:
                    data.extend(struct.pack("<" + "f"*channels, *point))
            else:
                data.extend(struct.pack("<%dI" % len(values), *values))
        document = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
                    "nodes": [{"mesh": 0, "name": name}], "buffers": [{"byteLength": len(data)}],
                    "bufferViews": views, "accessors": accessors,
                    "materials": [{"name": "M_FL_Fittings", "doubleSided": True}],
                    "meshes": [{"name": name, "primitives": [
                        {"attributes": {"POSITION": 0, "COLOR_0": 1, "TEXCOORD_0": 3},
                         "material": 0, "indices": 2}]}]}
        desc = bytearray(json.dumps(document).encode("utf-8"))
        desc.extend(b" " * (-len(desc) % 4))
        return (struct.pack("<4sIII4s", b"glTF", 2, 28 + len(desc) + len(data), len(desc), b"JSON")
                + desc + struct.pack("<I4s", len(data), b"BIN\x00") + data)


def fittings():
    mesh = Mesh()
    box = mesh.box
    # Set the glazing behind the brows and outboard of the runtime blue inserts.
    for side in (-1, 1):
        y = side * 390
        box((2116, y, 267), (52, 271, 7), STEEL)
        box((2091, y, 262), (5, 274, 11), DARK)
        box((2114, y, 155), (54, 263, 6), IRON)
        for col in (-72, 0, 72):
            cy = y + col
            box((2118, cy, 210), (5, 65, 99), DARK)
            box((2115, cy, 211), (3, 56, 90), (.032, .067, .086))
            for z in (181, 216, 240):
                box((2111, cy, z), (4, 65, 2), IRON)
        for sign in (-1, 1):
            box((2110, y + 112*sign, 208), (6, 7, 96), STEEL)
        # Downpipes, joiners, electrical risers and safety rails on the roof.
        box((2096, 556*side, 172), (13, 13, 342), IRON)
        for z in range(44, 342, 88):
            box((2096, 556*side, z), (17, 17, 7), DARK)
        box((2110, y, 326), (16, 414, 7), DARK)
        for dy in range(-174, 175, 87):
            box((2232, y+dy, 404), (4, 4, 70), STEEL)
        for z in (401, 438):
            box((2232, y, z), (4, 357, 4), STEEL)
        box((2092, side*199, 275), (36, 32, 42), STEEL)
        box((2071, side*199, 272), (9, 21, 27), AMBER)
        box((2082, side*199, 296), (42, 37, 6), DARK)
        # Break up long side walls with capped coping and service joints.
        box((1550, side*1450, 353), (2900, 32, 8), IRON)
        for x in range(210, 2970, 315):
            box((x, side*1438, 175), (16, 9, 350), STEEL)
        for x in (835, 1030, 1225, 1820, 2030):
            box((x, side*1450, 388), (4, 4, 71), STEEL)
        for z in (373, 395, 417):
            box((1432, side*1450, z), (1200, 2, 2), IRON)
    box((2100, 0, 352), (9, 1286, 19), STEEL)
    box((2100, 0, 364), (14, 1294, 5), IRON)
    # Vent box, grilles and two different height antenna rods.
    box((2540, 315, 432), (188, 280, 124), STEEL)
    box((2540, 315, 499), (212, 306, 13), IRON)
    for y in (254, 375):
        box((2443, y, 441), (10, 102, 70), DARK)
        for z in range(410, 474, 11):
            box((2436, y, z), (9, 98, 4), IRON)
    for y, height in ((325, 247), (364, 169)):
        box((2610, y, 506+height/2), (5, 5, height), STEEL)
        box((2610, y, 509+height), (8, 8, 8), AMBER)
    # Wrap the existing approach cover, leaving its silhouette and clear width intact.
    for x, y in ((900, 620), (1400, -600), (1850, 600), (2100, -650), (2500, 700)):
        for z in (9, 166, 179):
            box((x, y, z), (222, 122, 5), STEEL)
        for dx in (-103, -65, 65, 103):
            box((x+dx, y, 90), (6, 123, 180), DARK)
        for dy in (-53, -32, 32, 53):
            box((x, y+dy, 90), (223, 5, 180), IRON)
        box((x-112, y, 123), (3, 37, 16), IRON)
        box((x-114, y, 126), (2, 28, 4), (.39, .43, .39))
        for dy in (-52, 52):
            box((x-113, y+dy, 153), (3, 8, 14), AMBER)
    for side in (-1, 1):
        # Centre barrier side capping and sign surround, behind the runtime lettering.
        box((1650, 90*side, 194), (501, 5, 13), STEEL)
        box((1392, 73*side, 158), (6, 5, 65), DARK)
    box((1392, 0, 191), (5, 165, 8), STEEL)
    compound_hardware(mesh)
    return mesh


def compound_hardware(mesh):
    box = mesh.box
    # Utility panels are flush with the original closed walls. Door travel, mission
    # actors, pickup traces and the two painted outside lanes remain clear.
    for side in (-1, 1):
        # Paint the drop edge without suggesting a solid barrier or changing traversal.
        box((5750, 1478*side, .55), (5870, 11, .55), AMBER)
        for x in range(3020, 8640, 152):
            box((x, 1454*side, .6), (61, 8, .6), AMBER)
        for x, half_y in ((3650, 600), (4200, 1450), (7400, 900)):
            lo = 12 if x == 3650 else 310
            box((x, side*(half_y+lo)/2, 354), (33, half_y-lo, 10), IRON)
            for y in range(lo + 42, half_y, 224):
                box((x, side*y, 174), (24, 11, 348), STEEL)
        for x in (3670, 4184, 4216):
            y = side*(409 if x == 3670 else 374)
            box((x, y, 237), (10, 106, 92), STEEL)
            box((x, y, 281), (25, 119, 8), DARK)
            for z in range(204, 270, 12):
                box((x, y, z), (17, 93, 5), IRON)
        for x in (4152, 4248):
            box((x, side*224, 318), (29, 34, 39), DARK)
            box((x, side*224, 315), (33, 21, 21), AMBER)
        # Cable trunking and equipment racks on the Comms walls.
        for y in (side*900, side*650):
            rally = abs(y) == 650
            center, length = (8000, 1000) if rally else (6100, 2600)
            box((center, y, 353), (length, 32, 9), IRON)
            for z in (39, 280, 292):
                box((center, y, z), (length, 25, 6), STEEL)
            for x in range(center - length//2 + 36, center + length//2, 247):
                box((x, y, 175), (15, 29, 350), STEEL)
                box((x, y, 163), (17, 32, 17), AMBER)
        for x in (5690, 6000, 6310):
            for z in (269, 283):
                box((x, side*267, z), (294, 8, 6), STEEL)
            box((x, side*267, 113), (192, 13, 91), STEEL)
            for dx in (-67, 0, 67):
                box((x+dx, side*258, 111), (58, 6, 78), DARK)
                for z in range(88, 139, 12):
                    box((x+dx, side*254, z), (47, 6, 5), IRON)
                box((x+dx+15, side*253, 142), (10, 6, 3), AMBER)
        # Strip and edge details stay inside the height of the original cover.
        for x, y, width, depth in ((4200, 260, 220, 120), (5350 if side < 0 else 5600, 430, 260, 140),
                                   (6500 if side < 0 else 6800, 420, 400, 160), (7700, 300, 200, 120)):
            for z in (25, 160, 178):
                box((x, side*y, z), (width+3, depth+3, 5), STEEL)
            for dx in (-1, 1):
                box((x+dx*(width/2-12), side*y, 91), (9, depth+5, 173), IRON)
                for dy in (-1, 1):
                    box((x+dx*width/2, side*y+dy*(depth/2-14), 91), (5, 9, 173), DARK)
        box((7428, side*350, 300), (37, 29, 37), STEEL)
        box((7448, side*350, 298), (8, 16, 24), AMBER)
    box((8675, 0, .55), (11, 2945, .55), AMBER)
    # The communications dish is a landmark over the south wall, well above player height.
    box((6425, -900, 454), (30, 28, 212), STEEL)
    box((6425, -900, 381), (124, 46, 60), IRON)
    center = (6400, -900, 571)

    def dish(r, angle):
        y, z = r * math.cos(angle), r * math.sin(angle)
        depth = .0024*r*r
        return (center[0] + .43*z - .90*depth, center[1] + y, center[2] + .90*z + .43*depth)

    for i in range(32):
        a, b = math.tau*i/32, math.tau*(i+1)/32
        mesh.face([center, dish(34, a), dish(34, b)], IRON)
        for inner, outer in ((34, 68), (68, 102), (102, 136), (136, 143)):
            paint = DARK if outer == 143 else (.13, .17, .18) if i % 4 else IRON
            mesh.face([dish(inner, a), dish(outer, a), dish(outer, b), dish(inner, b)], paint)
    box((6340, -900, 598), (129, 7, 7), STEEL)
    box((6278, -900, 598), (27, 21, 21), IRON)


def landscape():
    mesh = Mesh()
    rng = Random(710)
    # Stepped rock faces and slightly offset ridge lines behind the playable sites.
    def point(angle, radius, z):
        return (3000 + math.cos(angle)*radius, math.sin(angle)*radius, z)

    for layer, radius in enumerate((38500, 26500, 20000)):
        tint = ((.235, .324, .395), (.144, .229, .286), (.08, .135, .153))[layer]
        last = None
        first = None
        for i in range(1201):
            a = (i / 1200 - .5) * math.tau
            offset = .75 * layer
            height = (.235 - .045 * layer + .046 * math.cos(6*a + offset + 2.1)
                      + .029 * math.sin(14*a + offset) + .011 * math.sin(41*a + 2*offset)
                      + .006 * math.cos(94*a - offset) + rng.uniform(-.005, .005))
            row = [point(a, radius + r, radius * z) for r, z in
                   ((-2200, -.11), (-1470, height*.46), (-730 + rng.uniform(-250, 250), height*.83),
                    (rng.uniform(-260, 260), height))]
            if i == 0:
                first = row
            elif i == 1200:
                row = first
            if last:
                for t in range(3):
                    gain = (.83 + t*.09 + .056*math.sin(26*a+offset)) * rng.uniform(.982, 1.018)
                    mesh.face([last[t], last[t+1], row[t+1], row[t]], tuple(k*gain for k in tint))
            last = row

    # Slope the valley floor below the raised access road. It is distant scenery,
    # well below the playable surface and the transport channel.
    last = None
    first = None
    for i in range(361):
        a = math.radians(i)
        row = [point(a, r, h) for r, h in (
            (0, -1300), (6800, -1280), (11100, -960 + 120*math.sin(11*a)),
            (14900, 30 + 220*math.sin(18*a) + 160*math.cos(5*a)), (20000, -200))]
        if i == 0:
            first = row
        elif i == 360:
            row = first
        if last:
            for j, color in enumerate(((.025, .051, .058), (.038, .069, .078),
                                        (.049, .089, .092), (.042, .072, .079))):
                vs = [last[j], last[j+1], row[j+1], row[j]]
                mesh.face(vs[:3] if j == 0 else vs, color)
        last = row
    # Each spruce is made of staggered branch fans. Variation is deterministic.
    for r, count, ground, scale in ((18400, 530, 770, 1.1), (15300, 466, 5, 1.0)):
        for i in range(count):
            a = (i / count - .5) * math.tau + rng.uniform(-.003, .003)
            radius = r + rng.uniform(-820, 800)
            height = rng.uniform(1120, 2520) * scale
            base = ground + 240 * math.sin(a * 18) + 180 * math.cos(a * 5)
            x, y, z = point(a, radius, base)
            shade = rng.uniform(.70, 1.18) * scale**4
            c = tuple(v*shade for v in (.033, .078, .078))
            for j in range(6):
                top = z + height * (1 - j*.116)
                width = height * (.03 + j*.014)
                # Fan cuts make the crown readable without alpha cards or an extra texture.
                crown = (x, y, top)
                prev = None
                for k in range(8):
                    d = 2 * math.pi * k / 7 + j * .39
                    span = width * rng.uniform(.72, 1.14)
                    v = (x + span*math.cos(d), y + span*math.sin(d),
                         top - height * rng.uniform(.187, .272))
                    if prev:
                        mesh.face([crown, prev, v], c)
                    prev = v
            # Carry the tree base down to meet its slope.
            low = point(a, radius, -430)
            right = point(a+.001, radius, -430)
            mesh.face([low, right, point(a+.001, radius, z+height*.38),
                       point(a, radius, z+height*.38)], c)
    return mesh


def ridge_finish():
    # A softly shaded horizon. Small triangle normals must not flash in the sun.
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_FL_Distance", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = EDIT.create_material_expression(mat, unreal.MaterialExpressionVertexColor)
    gain = EDIT.create_material_expression(mat, unreal.MaterialExpressionMultiply)
    gain.set_editor_property("const_b", 1.2)
    if not (EDIT.connect_material_expressions(color, "RGB", gain, "A")
            and EDIT.connect_material_property(gain, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)):
        raise RuntimeError("Horizon material connection failed")
    EDIT.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_NANITE)
    EDIT.layout_material_expressions(mat)
    EDIT.recompile_material(mat)
    save(mat)
    return mat


def create_scenery():
    require_clean_editor()
    if LIB.does_directory_exist(FOLDER):
        raise RuntimeError("Refusing to replace " + FOLDER)
    OUTPUT.mkdir(exist_ok=True, parents=True)
    tasks = []
    for name, geom in (("SM_FL_Ridge", landscape()), ("SM_FL_Hardware", fittings())):
        source = OUTPUT / (name + ".glb")
        source.write_bytes(geom.glb(name))
        task = unreal.AssetImportTask()
        task.filename = str(source)
        task.destination_path = FOLDER
        task.automated = task.save = True
        task.replace_existing = False
        tasks.append(task)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    tools.import_asset_tasks(tasks)
    material = tools.create_asset("M_FL_Fittings", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("two_sided", True)
    vertex = EDIT.create_material_expression(material, unreal.MaterialExpressionVertexColor)
    fill = EDIT.create_material_expression(material, unreal.MaterialExpressionMultiply)
    fill.set_editor_property("const_b", .28)
    if not (EDIT.connect_material_property(vertex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
            and EDIT.connect_material_expressions(vertex, "RGB", fill, "A")
            and EDIT.connect_material_property(fill, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)):
        raise RuntimeError("Vertex color connection failed")
    EDIT.layout_material_expressions(material)
    EDIT.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_NANITE)
    EDIT.recompile_material(material)
    save(material)
    distance = ridge_finish()
    meshes = [LIB.load_asset(p) for p in LIB.list_assets(FOLDER)]
    meshes = [asset for asset in meshes if isinstance(asset, unreal.StaticMesh)]
    if len(meshes) != 2:
        raise RuntimeError("Expected the two original scenery meshes")
    for mesh in meshes:
        mesh.set_material(0, distance if mesh.get_name() == "SM_FL_Ridge" else material)
        save(mesh)
    return [m.get_path_name() for m in meshes]


if __name__ == "__main__":
    unreal.log(str(create_scenery()))

"""First Light placement data. Every mesh comes directly from a Fab import.

Dimensions and locations are in centimetres. The stock Unreal cloud layer
and the two existing map lights supply the sky. No mesh or texture authoring.
"""
from random import Random

import unreal
from import_first_light_fab import ROOT


CLOUD = ROOT + "/Finishes/MI_FL_Clouds"
SUN = 3.5
SKY = 3.15
SUN_ANGLE = 12.0
SPRUCES = "/Game/PN_interactiveSpruceForest/Meshes/"


def scan(folder, prefix=""):
    mesh = prefix + folder.rsplit("_", 1)[-1] + "_tier_2"
    return f"/Game/Fab/Megascans/3D/{folder}/Medium/{mesh}/StaticMeshes/{mesh}"


ROCK = scan("Massive_Tundra_Rock_Formation_wcrmbiar")
CLIFF = scan("Nordic_Forest_Cliff_Large_xibsff1")
SHEET = scan("Corrugated_Metal_Sheet_vb1kfhv")
TARP = scan("Industrial_Junkyard_Storage_Pallet_Wood_Tarp_xiwcfassc")
STOCK = scan("Tarped_Crate_vh3lbfy")
CASE = scan("Wooden_Military_Crate_ucooedgfa", "SM_")
BAGS = scan("Military_Trenches_Pile_Sandbag_Canvas_01_yd0tae2", "SM_")
STACK = scan("Military_Trenches_Equipment_Sandbag_Canvas_Stack_01_yd0pbia", "SM_")
DRUM = scan("Rusty_Metal_Barrel_ui1maewga")
BOX = scan("Electrical_Box_uiohcfnfa")
ROLL = scan("Urban_Camping_Gear_Bag_Canvas_Large_xmgddirh", "SM_")
WINDOW = scan("Industrial_Abandoned_Factory_Window_Worn_01_xervfde", "SM_")
BULKHEAD = scan("Rusty_Bulkhead_Light_vgyidfpaw")
LAMP = scan("Industrial_Purification_Plant_Lamp_Metal_Rusty_xmomfit", "SM_")
PATCH = scan("Military_Trenches_Debris_Patch_Rock_Corner_ydyqbjds", "SM_")
SACKS = scan("Military_Trenches_Barrier_Sandbag_Canvas_01_yd0laif", "SM_")
CONSOLE = scan("Industrial_Abandoned_Factory_Panel_Console_Modular_01_xk0ldeziy", "SM_").rsplit("/", 1)[0]
CHIPS = scan("Asphalt_Debris_Pack_tlhjacuva").rsplit("/", 1)[0]
GRASS = "/Game/Fab/Megascans/Plants/Wild_Grass_vlkhcbxia/Medium/vlkhcbxia_tier_2/StaticMeshes/SM_vlkhcbxia_Var"


def layout():
    result = {}

    def put(name, path, x, y, z, yaw=0, scale=1, pitch=0, roll=0):
        if name in result:
            raise ValueError("Duplicate scenery name " + name)
        size = scale if isinstance(scale, tuple) else (scale, scale, scale)
        result[name] = path, (x, y, z), yaw, roll, size, pitch

    # Look beyond the short playable yard. Leave the Dovren, FOB, depot
    # and water transit volumes unobstructed. Sink the scanned rock bases.
    for i, (x, y, z, yaw, size) in enumerate((
        (48500, -26800, -1750, 53, (7.8, 6.5, 10)),
        (65700, 7400, -1540, 109, (10, 9, 9.7)),
        (36700, 28700, -1450, 118, (5.8, 6.2, 7.6)),
        (20200, -34400, -1100, -12, (6, 4, 5.1)),
        (-38800, -22000, -1500, -58, (7, 6, 7.3)),
        (-54000, 11000, -2000, -118, (9, 8, 10.5)),
        (-10100, 40000, -1470, -170, (8, 6, 6.1)),
        (20600, -4300, -740, 84, (2.3, 2.1, 2.6)),
        (23400, 6800, -610, -54, (2.0, 2.5, 2.2)),
        (-17600, 2000, -860, -82, (3.2, 2.6, 2.7)),
    )):
        put(f"Upland_{i:02}", ROCK, x, y, z, yaw, size)

    rng = Random(804)
    trees = [SPRUCES + f"{form}/low/spruce_{form}_0{variant}_low"
             for form, variant in (("full", 1), ("full", 2), ("full", 3), ("half", 1), ("half", 2))]
    for side in (-1, 1):
        for i, x in enumerate((-80, 1820, 3290, 5140, 6760, 8730, 10650)):
            put(f"Cut_{side}_{i}", CLIFF, x, side * rng.randint(1810, 2280), -142,
                (0 if side == 1 else 180) + rng.randint(-11, 11),
                (rng.uniform(1.35, 1.9), 1.7, rng.uniform(1.1, 1.8)))
        for i in range(45):
            x = -1150 + i * 287 + rng.randint(-90, 90)
            y = rng.randint(1870, 3340)
            if side == 1 and 6950 < x < 11150:
                y = rng.randint(1880, 2350)
            put(f"Treeline_{side}_{i:02}", rng.choice(trees), x, y * side,
                rng.randint(-90, 22), rng.randrange(360), rng.uniform(.77, 1.62))
        for i in range(30):
            x = rng.randint(14600, 17700) if side == 1 else rng.randint(-2770, -1340)
            y = -6270 + i * 435 + rng.randint(-145, 145)
            put(f"Forest_{side}_{i:02}", rng.choice(trees), x, y, -30,
                rng.randrange(360), rng.uniform(1.0, 1.94))
        for i, x in enumerate((123, 1075, 2750, 3610, 4810, 6060, 7330, 8460)):
            # Low tufts along seams. Neither the squad lane nor a pickup gets a new obstacle.
            for j in range(4):
                y = 1425 if x < 3000 else 921 if 4700 <= x < 7400 else 1478
                put(f"Verge_{side}_{i}_{j}", GRASS + rng.choice("ADEG"),
                    x + rng.randint(-99, 120), side * (y - rng.randint(1, 23)),
                    -1, rng.randrange(360), rng.uniform(.6, 1.5))
    for i, (x, y, z) in enumerate(((785, 570, 0), (1320, -534, 0), (2060, -560, 0),
                                    (2010, 563, 0), (1218, 282, 0), (1658, -290, 0),
                                    (4219, -472, 0), (4150, 505, 0), (7340, -791, 7),
                                    (5140, 876, 7), (7690, 604, 7), (8490, -614, 7))):
        for j in range(3):
            put(f"Crack_{i:02}_{j}", GRASS + rng.choice("ADEG"), x + rng.randint(-30, 30),
                y + rng.randint(-11, 11), z - 1, rng.randrange(360), rng.uniform(.5, 1.2))

    # The old yard ends at the berm. Keep ground in the distance visible below the canopy.
    for i, (x, y, z, yaw) in enumerate(((-779, -933, -247, 89), (-721, 485, -230, 95),
                                         (-940, 1866, -176, 73), (13970, 358, -77, -97))):
        put(f"Berm_{i}", CLIFF, x, y, z, yaw, (1.62, 1.55, 1.26))
    # A rock cut below the rim closes the view under the outer lanes.
    # No walkable surface is added beyond the edge of the authored route.
    for side in (-1, 1):
        for i, x in enumerate((3380, 4630, 5820, 7040, 8190)):
            put(f"RockCut_{side}_{i}", CLIFF, x, side * 1504, -203 - 52 * (i % 3),
                0 if side > 0 else 180, (1.29, 1.49, .8 + (i % 3) * .085))
        for i, x in enumerate((2650, 7390)):
            put(f"Talus_{side}_{i}", ROCK, x, side * 2290, -548, 3 if side > 0 else 178,
                (.72, .77, .44))
        # The original ferry crossing is centred three metres north of the yard.
        for i, x in enumerate((9320, 10480, 11760, 12890)):
            put(f"Foreshore_{side}_{i}", CLIFF, x, 300 + 912 * side, -181 if i % 2 else -263,
                (0 if side > 0 else 180) + (i * 3 - 4), (1.36, 1.68, .97))
            for j in range(3):
                put(f"BankTree_{side}_{i}_{j}", trees[(i + j) % len(trees)], x + j * 286,
                    300 + side * (1180 + 74 * j), -56, 68 * i + 27 * j, 1.05 + j * .17)
        put(f"Bank_{side}", ROCK, 11091, 300 + side * 1852, -462, 0 if side == 1 else 180,
            (.78, .72, .5))
    put("Landfall", ROCK, 14657, 323, -232, 93, (.73, 1.06, .71))
    put("DockSacks", SACKS, 12521, -37, 120, 4)
    put("DockCargo", TARP, 12724, 638, 119, -11)
    put("DockDrum", DRUM, 12680, 549, 120, 23)
    for i, (x, y, z, yaw) in enumerate(((1041, 562, 0, 18), (1530, -540, 0, -103),
                                        (1452, -85, 7, 37), (2054, 504, 0, 165),
                                        (884, -347, 0, 98), (2321, 802, 0, 150),
                                        (1309, -1353, 0, -10), (4211, 716, 0, 147),
                                        (5194, -458, 7, 99), (5810, 875, 7, 180),
                                        (7432, -415, 7, 85), (7684, 370, 7, -95))):
        put(f"Spall_{i}", PATCH, x, y, z - 2, yaw, rng.uniform(.8, 1.6))
        for j in range(4):
            mesh = CHIPS + f"/tlhjacuva_LOD0_TIER2_00{rng.randrange(5)}"
            put(f"Loose_{i}_{j}", mesh, x + rng.randint(-91, 53), y + rng.randint(-66, 66),
                z + .25, rng.randint(-180, 180), rng.uniform(.4, 1.25))

    # Salvaged iron on the existing walls and roof. Open end and door arc stay clear.
    for side in (-1, 1):
        for i in range(4):
            put(f"Liner_{side}_{i}", SHEET, 11 + i * 201, side * 385, 186,
                0, (1, 1.87, .9), roll=90 * side)
        for i in range(4):
            put(f"Awning_{side}_{i}", SHEET, 594, side * (44 + i * 85), 357,
                0, (1.23, 1.09, .74), pitch=-3)
        # The first edge of this scan is its pivot.
        put(f"Window_{side}", WINDOW, 2113, side * 390 + 111, 145, -90, (1.2, 1.0, .89))
        put(f"BayLight_{side}", BULKHEAD, 2126, side * 236, 245, 90, 1.45)
        put(f"OuterLight_{side}", LAMP, 2152, side * 520, 363, -48 if side == 1 else 13, 1.1)
        put(f"CommsLight_{side}", BULKHEAD, 5529, side * 244, 292, 90, 1.4)
        put(f"Panel_{side}", BOX, 2110, side * 548, 210, 90, 1.4)
        put(f"TurnLamp_{side}", BULKHEAD, 4836, side * 910, 229, 0 if side > 0 else 180, 1.37)
        put(f"LaneLamp_{side}", BULKHEAD, 7274, side * 911, 233, 0 if side > 0 else 180, 1.35)
        put(f"Latch_{side}", BOX, 4187, side * 367, 155, 90, 1.12)
        put(f"Wiring_{side}", BOX, 7386, side * 458, 173, 90, 1.25)
        for i in range(4):
            put(f"Cladding_{side}_{i}", SHEET, 5662 + i * 201, side * 255, 207,
                0, (1, 1.14, 1), roll=side * 90)

    # Keep cargo against existing cover. Nothing added here can be looted.
    put("VaultLight", BULKHEAD, 77, 103, 349, 0, 1.94, roll=90)
    put("GatehousePower", BULKHEAD, 385, -364, 263, 0, 1.4)
    put("RoomLight", BULKHEAD, 3632, -136, 240, 90, 1.35)
    put("MusterLamp", BULKHEAD, 7436, 8, 316, -90, 1.5)
    put("Bedroll", ROLL, 289, -247, 184, -7, .9)
    put("Kit", CASE, 183, -270, 184, 87, .89)
    put("Boots", BAGS, 198, -342, 0, 166, .89)
    put("StoresBox", STOCK, -88, 326, 2, 20)
    put("StoresDrum", DRUM, -110, 252, 1, 83)
    put("Fuse", BOX, 292, 381, 163, 180, 1.1)
    for i, (x, y, yaw) in enumerate(((900, 620, 0), (1400, -600, 180),
                                    (1850, 600, 180), (2100, -650, 0), (2500, 700, 180))):
        put(f"Freight_{i}", TARP, x, y, -2, yaw, (1.48, 1.19, 1.78))
    put("SpareFuel", DRUM, 925, 712, 1, -63)
    put("Drained", DRUM, 990, 715, 1, 33)
    put("Dunnage", BAGS, 1370, -702, 0, 14, 1.13)
    # A field reinforcement of the solid road stop. Do not add a taller sight blocker.
    for i in range(2):
        put(f"Shield_{i}", STACK, 1388, -45 + i * 89, 7, 90, (1.04, 1.02, 1.01))
    # Contiguous bags run along both faces of the existing solid road stop.
    for side in (-1, 1):
        put(f"Sacks_{side}", SACKS, 1650, side * 67, 197, 0, (1.45, 1, .63))
        put(f"CornerSacks_{side}", SACKS, 4200, side * 260, 176, 0, (.67, 1.8, .69))
        for j in range(2):
            x = (6500 if side == -1 else 6800) + (-165 + j * 155) * side
            put(f"Relay_{side}_{j}", CONSOLE + "/xk0ldeziy_LOD0_TIER2_002",
                x, side * 382, 7, 180 if side < 0 else 0, (1.8, .65, .81))
        for i in range(3):
            put(f"Checkpoint_{side}_{i}", STACK, 4200 + 80 * (i-1), side * 260, 7,
                0 if side == 1 else 180, (.85, 1.18, 1.68))
        for face in (-1, 1):
            for row in range(4):
                put(f"Revetment_{side}_{face}_{row}", SACKS, 4200 + (row % 2) * 3,
                    side * (260 + face * 39), 2 + row * 43, 180 if (row + face) % 2 else 0,
                    (.64, 1.24, 1.13))
        put(f"Supply_{side}", TARP, 7700, side * 300, 5, 0 if side > 0 else 180, (1.34, 1.2, 1.71))
    put("DeskPower", CONSOLE + "/xk0ldeziy_LOD0_TIER2_002", 2608, -209, 7, -90, (1.30, .7, .8))
    put("OfficeStorage", TARP, 3320, 280, 6, 180, (1.48, 1.19, 1.70))
    put("OfficeCase", CASE, 2720, -248, 180, -7, 1.1)
    put("OfficePanel", BOX, 2892, -12, 177, 180, 1.61)
    put("OfficeFeed", BOX, 3638, -451, 136, 90, 1.4)
    put("OfficeStock", STOCK, 3586, -533, 9, 192)
    put("OfficeDrum", DRUM, 3602, -461, 8, -35)
    put("OfficeDrumB", DRUM, 3590, 528, 8, 150)
    put("Storage", STOCK, 5919, 809, 10, 14)
    put("CommsHessian", BAGS, 6404, -446, 180, -27)
    put("EastCases", CASE, 6890, 407, 180, 11, 1.1)
    put("EastBag", ROLL, 6663, 418, 180, -4)
    put("SpareCrate", CASE, 12725, 460, 120, 4)
    put("Pile", BAGS, 7761, 302, 142, 103)
    put("RadioPower", BOX, 7414, -454, 220, -90, 1.27)
    return result


def tune_lights(actors):
    sun = actors["FL_DirectionalLight"].get_component_by_class(unreal.DirectionalLightComponent)
    sky = actors["FL_SkyLight"].get_component_by_class(unreal.SkyLightComponent)
    sun.modify()
    sun.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.set_intensity(SUN)
    sun.set_light_color(unreal.LinearColor(.84, .9, 1))
    sun.set_light_source_angle(SUN_ANGLE)
    sun.set_light_source_soft_angle(6.0)
    sun.set_specular_scale(.09)
    sky.modify()
    sky.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.set_real_time_capture(True)
    sky.set_intensity(SKY)
    sky.set_light_color(unreal.LinearColor(.91, .955, 1))
    sky.set_lower_hemisphere_color(unreal.LinearColor(.014, .016, .018))


def use_shadows(name, path):
    # Distant foliage and road chips do not need virtual shadow map pages.
    return not (path == ROCK or path.startswith((GRASS, CHIPS)) or name.startswith("Forest_"))


def grade(volume):
    volume.set_editor_property("unbound", True)
    volume.set_editor_property("priority", 1.0)
    settings = volume.settings
    # Leave exposure bias and the turn-dependent colour gain to BHFirstLightSite.
    for key, value in (("auto_exposure_min_brightness", -1.3),
                       ("local_exposure_highlight_contrast_scale", .65),
                       ("local_exposure_shadow_contrast_scale", .66),
                       ("color_saturation", unreal.Vector4(1, 1, 1, .70)),
                       ("color_contrast", unreal.Vector4(1, 1, 1, 1.015)),
                       ("bloom_intensity", .16), ("vignette_intensity", .25)):
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    volume.set_editor_property("settings", settings)

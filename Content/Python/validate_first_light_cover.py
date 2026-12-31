"""Read-only in First Light PIE after navigation finishes building on the server."""

import unreal


def _crosses(a, b, bounds):
    """Clip one ground-plane segment against the physical cover footprint."""
    center, extent = bounds
    enter, leave = 0.0, 1.0
    for axis in ("x", "y"):
        p = getattr(a, axis)
        delta = getattr(b, axis) - p
        offset = getattr(center, axis) - p
        radius = getattr(extent, axis)
        if abs(delta) < 1e-6:
            if abs(offset) > radius:
                return False
            continue
        lo, hi = sorted(((offset - radius) / delta, (offset + radius) / delta))
        enter, leave = max(enter, lo), min(leave, hi)
    return enter <= leave


def validate():
    actors = unreal.GameplayStatics.get_all_actors_of_class
    nav = unreal.NavigationSystemV1
    worlds = [w for w in unreal.EditorLevelLibrary.get_pie_worlds(True)
              if w.get_name().endswith("L_FirstLight_Graybox")
              and any(p.has_authority() for p in actors(w, unreal.BHCharacter))]
    if len(worlds) != 1 or nav.is_navigation_being_built(worlds[0]):
        raise RuntimeError("Wait for one active First Light server and a finished navigation build.")
    world = worlds[0]
    blocks = {}
    for actor in actors(world, unreal.StaticMeshActor):
        label = actor.get_actor_label()
        if label not in ("FL_CompoundCoverNorth", "FL_CompoundCoverSouth"):
            continue
        mesh = actor.static_mesh_component
        bounds = actor.get_actor_bounds(True)
        response = mesh.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)
        if (not mesh.get_editor_property("can_ever_affect_navigation")
                or response != unreal.CollisionResponseType.ECR_BLOCK
                or bounds[1].z < 80 or label in blocks):
            raise RuntimeError("Check collision, navigation and unique cover label on " + label)
        blocks[label] = bounds
    if len(blocks) != 2:
        raise RuntimeError("Expected both solid Comms barricades.")
    # The first probe starts at the observed south-cover stall. The second
    # exercises the reverse side. Both should detour before heading to Security.
    goal = unreal.Vector(4550, 50, 40)
    for origin in (unreal.Vector(5514, -380, 97), unreal.Vector(5780, 390, 97)):
        path = nav.find_path_to_location_synchronously(world, origin, goal)
        if not path or path.is_partial() or len(path.path_points) < 2:
            raise RuntimeError("No complete path from " + str(origin))
        for a, b in zip(path.path_points, path.path_points[1:]):
            for label, footprint in blocks.items():
                if _crosses(a, b, footprint):
                    raise RuntimeError("Path cuts through " + label)
    return "PASS two complete routes around solid Comms cover"


# Each entry aims at the middle of a particular exposed face. Its offset
# places the probe outside the shape without crossing a different blocker.
_FACES = (
    ("StoresDrum", 205, 0), ("StoresBox", 205, 0),
    ("SpareFuel", 0, 235), ("Drained", 0, 235), ("Dunnage", 0, -180),
    ("Shield_0", -180, 0), ("Shield_1", -180, 0),
    ("GuardL", 0, -175), ("GuardR", 0, 175),
    ("AdminL", -185, 0), ("AdminR", -185, 0),
    ("OfficeDrum", -128, 0), ("OfficeDrumB", -128, 0), ("OfficeStock", -128, 0),
    ("SecurityL", -190, 0), ("SecurityR", -190, 0), ("Storage", 0, -179),
    # Start between the patrol's wheels and the north barrier. The previous
    # starting point is now inside the forward wheel.
    ("RallyL", 0, 163), ("RallyR", 0, -88),
    ("Freight", 0, -176), ("Stores", 0, 198),
    ("Kit", 0, 201), ("Bedroll", 0, 205), ("OfficeCase", 0, 192),
    ("CornerSacks_-1", -132, 0), ("CornerSacks_1", -132, 0),
    ("CommsHessian", -212, 0), ("EastCases", 0, 218), ("EastBag", 0, 195),
    ("Sacks_-1", 0, -175), ("Sacks_1", 0, 175),
)


def _hit_actor(result):
    if not result:
        return None
    # HitResult in the UE 5.9 Python bindings exposes the actor at field 9.
    fields = result.to_tuple()
    return fields[9] if fields[0] and not fields[1] else None


def _probe_world(world):
    import first_light_cover as cover
    actors = unreal.GameplayStatics.get_all_actors_of_class
    props = {}
    for actor in actors(world, unreal.StaticMeshActor):
        if not actor.actor_has_tag("BH_Fab_FirstLight_01"):
            continue
        name = actor.get_actor_label().removeprefix("FL_Fab_")
        if name in props:
            raise RuntimeError("Duplicate placement " + name)
        props[name] = actor
    if len(_FACES) != len(cover.SOLIDS) or {entry[0] for entry in _FACES} != cover.SOLIDS:
        raise RuntimeError("Update the cover probes to match the placements.")
    ignored = actors(world, unreal.Pawn)
    debug = unreal.DrawDebugTrace.NONE
    visibility = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
    radius, height = unreal.get_default_object(unreal.BHCharacter).capsule_component.get_scaled_capsule_size()
    for name, dx, dy in _FACES:
        actor = props.get(name)
        if not actor or not cover.matches(name, actor):
            raise RuntimeError("Missing or misconfigured cover " + name + " in " + world.get_name())
        center, _ = actor.get_actor_bounds(False)
        start = center + unreal.Vector(dx, dy, 0)
        end = center - unreal.Vector(dx, dy, 0) * (19 / (abs(dx) + abs(dy)))
        hit = unreal.SystemLibrary.line_trace_single(world, start, end, visibility, True, ignored, debug)
        if _hit_actor(hit) != actor:
            raise RuntimeError("Rifle trace missed " + name + " in " + world.get_name())
        if name in cover.GROUND:
            start.z = end.z = height + 11
            hit = unreal.SystemLibrary.capsule_trace_single_by_profile(
                world, start, end, radius, height, "Pawn", False, ignored, debug)
            if _hit_actor(hit) != actor:
                raise RuntimeError("Body sweep missed " + name + " in " + world.get_name())

    # A wide invisible box around the stacked drums would pass the positive
    # tests. Keep a clear sight line over the lid and another at the side.
    for x, z in ((925, 105), (1040, 48)):
        hit = unreal.SystemLibrary.line_trace_single(
            world, unreal.Vector(x, 950, z), unreal.Vector(x, 687, z), visibility, True, ignored, debug)
        if hit:
            raise RuntimeError("Oversized cover at " + str((x, z)))
    return props


def validate_placements():
    """Run on the dressed level, after startup, with an authority and any number of clients."""
    validate()
    worlds = [w for w in unreal.EditorLevelLibrary.get_pie_worlds(True)
              if w.get_name().endswith("L_FirstLight_Graybox")]
    for world in worlds:
        props = _probe_world(world)
        if not any(p.has_authority() for p in unreal.GameplayStatics.get_all_actors_of_class(
                world, unreal.BHCharacter)):
            continue
        for start, end, obstacles in (
                ((600, 735), (1240, 735), ("SpareFuel", "Drained")),
                ((5740, 761), (6250, 790), ("Storage",)),
                ((710, 830), (3950, 50), ()), ((650, -835), (3950, 0), ()),
                ((1750, 235), (2350, 35), ()), ((1850, -235), (2350, -35), ()),
                ((7400, 1180), (8020, 40), ()), ((7400, -1180), (8020, 40), ())):
            route = unreal.NavigationSystemV1.find_path_to_location_synchronously(
                world, unreal.Vector(*start, 90), unreal.Vector(*end, 90))
            if not route or route.is_partial() or len(route.path_points) < 2:
                raise RuntimeError("No complete cover route from " + str(start))
            for a, b in zip(route.path_points, route.path_points[1:]):
                for name in obstacles:
                    if _crosses(a, b, props[name].get_actor_bounds(True)):
                        raise RuntimeError("Path crosses " + name)
    return f"PASS 31 impacts, 21 body sweeps and two clear traces per world ({len(worlds)}), ten routes"


if __name__ == "__main__":
    unreal.log(validate())

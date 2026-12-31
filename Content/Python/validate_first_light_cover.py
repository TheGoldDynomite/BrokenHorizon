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


if __name__ == "__main__":
    unreal.log(validate())

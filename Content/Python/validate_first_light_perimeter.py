"""Inspect runtime collision on every loaded copy of the First Light yard."""

import unreal


def validate():
    worlds = [w for w in unreal.EditorLevelLibrary.get_pie_worlds(True)
              if w.get_name().endswith("L_FirstLight_Graybox")]
    if not worlds:
        raise RuntimeError("Start First Light PIE and wait for both players.")
    channel = unreal.CollisionChannel
    response = unreal.CollisionResponseType
    expected = {
        (4200, -1525, 250): (4550, 25, 350),
        (4200, 1525, 250): (4550, 25, 350),
        (-325, 0, 250): (25, 1500, 350),
        (8725, 0, 250): (25, 1500, 350),
    }
    for world in worlds:
        floors = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor)
                  if a.get_actor_label() == "FL_Ground"]
        if len(floors) != 1:
            raise RuntimeError("Missing or duplicate FL_Ground in " + world.get_path_name())
        edges = [e for e in floors[0].get_components_by_class(unreal.BoxComponent)
                 if "FirstLightFootBoundary" in map(str, e.get_editor_property("component_tags"))]
        if len(edges) != 4:
            raise RuntimeError("Expected four runtime edges in " + world.get_path_name())
        actual = {}
        for edge in edges:
            where = tuple(round(c) for c in edge.get_world_location().to_tuple())
            actual[where] = tuple(round(c) for c in edge.get_scaled_box_extent().to_tuple())
            if (edge.get_collision_enabled() != unreal.CollisionEnabled.QUERY_ONLY
                    or edge.get_collision_object_type() != channel.ECC_WORLD_STATIC
                    or edge.get_collision_response_to_channel(channel.ECC_PAWN) != response.ECR_BLOCK
                    or edge.get_editor_property("can_ever_affect_navigation")
                    or edge.get_editor_property("generate_overlap_events")):
                raise RuntimeError("Check foot collision and navigation at " + str(where))
            for test in (channel.ECC_VISIBILITY, channel.ECC_CAMERA,
                         channel.ECC_WORLD_DYNAMIC, channel.ECC_VEHICLE):
                if edge.get_collision_response_to_channel(test) != response.ECR_IGNORE:
                    raise RuntimeError("Unexpected block on " + str(test) + " at " + str(where))
        if actual != expected:
            raise RuntimeError("Unexpected footprint in " + world.get_path_name() + " " + str(actual))
    return "PASS four pawn-only edges per world, %d worlds checked" % len(worlds)


if __name__ == "__main__":
    unreal.log(validate())

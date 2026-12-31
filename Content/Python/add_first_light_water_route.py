"""Add a missing First Light river or launch without replacing authored data.

The original shipped footprint is repaired in game by BHWaterSurface and
BHFieldTransport. Existing actors, including their cargo, remain untouched.
"""

import unreal


MAP_PATH = "/Game/BrokenHorizon/Maps/L_FirstLight_Graybox"
WATER_CLASS = "/Script/BrokenHorizon.BHWaterSurface"
TRANSPORT_CLASS = "/Script/BrokenHorizon.BHFieldTransport"
WATER_ID = "FirstLightWaterRoute01"
TRANSPORT_ID = "FirstLightWatercraft01"
TAG = "BH_Auto_FirstLight_Water"
LOCATION = unreal.Vector(10700.0, 300.0, 0.0)
TRANSPORT_LOCATION = unreal.Vector(8925.0, 300.0, 0.0)
TRANSPORT_CARGO_SUPPLY = 15.0
TRANSPORT_CARGO_SOURCE = unreal.Name("WesternFOB")
TRANSPORT_CARGO_DESTINATION = unreal.Name("EasternDepot")


def _find_existing():
    # UE names authored instances BHWaterSurface_N. Match the durable ID
    # instead, so running the setup again cannot stack another surface.
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    matches = [actor for actor in actors if isinstance(actor, unreal.BHWaterSurface)
               and str(actor.get_editor_property("water_id")) == WATER_ID]
    return min(matches, key=lambda actor: actor.get_name(), default=None)


def _find_transport():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    matches = [a for a in actors if isinstance(a, unreal.BHFieldTransport)
               and str(a.get_editor_property("persistence_id")) == TRANSPORT_ID]
    if len(matches) > 1:
        raise RuntimeError("Check duplicate watercraft IDs before authoring")
    return matches[0] if matches else None


def _ensure_watercraft():
    existing = _find_transport()
    if existing:
        return existing

    transport_class = unreal.load_class(None, TRANSPORT_CLASS)
    if not transport_class:
        unreal.log_error("[FirstLight Water] Native transport class unavailable")
        return None

    transport = unreal.EditorLevelLibrary.spawn_actor_from_class(
        transport_class, TRANSPORT_LOCATION, unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)
    )
    if not transport:
        unreal.log_error("[FirstLight Water] Watercraft spawn failed")
        return None

    transport.set_actor_label("FirstLight Waterborne Cargo Transport")
    transport.tags = list(transport.tags) + [unreal.Name(TAG)]
    transport.set_editor_property("persistence_id", unreal.Name(TRANSPORT_ID))
    transport.set_editor_property("waterborne_transport", True)
    transport.set_editor_property("water_surface_z", 0.0)
    transport.configure_authored_cargo(
        TRANSPORT_CARGO_SUPPLY,
        TRANSPORT_CARGO_SOURCE,
        TRANSPORT_CARGO_DESTINATION,
    )
    return transport


def main():
    unreal.EditorLevelLibrary.load_level(MAP_PATH)
    if not unreal.EditorLevelLibrary.get_editor_world():
        unreal.log_error("[FirstLight Water] Editor world unavailable")
        return False

    existing = _find_existing()
    if existing and _find_transport():
        unreal.log("[FirstLight Water] Preserved existing route and cargo")
        return True
    if not existing:
        water_class = unreal.load_class(None, WATER_CLASS)
        if not water_class:
            unreal.log_error("[FirstLight Water] Native water class unavailable")
            return False

        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
            water_class, LOCATION, unreal.Rotator(0.0, 0.0, 0.0)
        )
        if not actor:
            unreal.log_error("[FirstLight Water] Spawn failed")
            return False

        actor.set_actor_label("FirstLight Water Route")
        actor.tags = list(actor.tags) + [unreal.Name(TAG)]
        actor.set_editor_property("water_id", unreal.Name(WATER_ID))
        actor.set_editor_property(
            "surface_extents", unreal.Vector(2000.0, 900.0, 120.0)
        )
        actor.set_editor_property("surface_height", 0.0)
        actor.set_editor_property("infantry_speed_multiplier", 0.60)

    if not _ensure_watercraft():
        return False
    unreal.EditorLevelLibrary.save_current_level()
    watercraft = _find_transport()
    unreal.log(
        "[FirstLight Water] Authored %s and %s cargo=%.1f source=%s destination=%s"
        % (
            WATER_ID,
            TRANSPORT_ID,
            watercraft.get_cargo_supply() if watercraft else 0.0,
            watercraft.get_cargo_source_sector_id() if watercraft else "None",
            watercraft.get_cargo_destination_sector_id()
            if watercraft
            else "None",
        )
    )
    return True


if __name__ == "__main__":
    main()

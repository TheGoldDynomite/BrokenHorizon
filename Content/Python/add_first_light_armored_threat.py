"""Author a missing armored threat on a clean First Light level in UE 5.9."""

import unreal

from import_first_light_fab import require_clean_editor


MAP_PATH = "/Game/BrokenHorizon/Maps/L_FirstLight_Graybox"
THREAT_ID = "FirstLightArmoredThreat01"
TAG = "BH_Auto_FirstLight_ArmoredThreat"
LOCATION = unreal.Vector(8125, 410, 92)
ROTATION = unreal.Rotator(yaw=180)


def main():
    require_clean_editor()
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if editor.get_editor_world().get_path_name().split(".")[0] != MAP_PATH:
        if not levels.load_level(MAP_PATH) or editor.get_editor_world().get_path_name().split(".")[0] != MAP_PATH:
            raise RuntimeError("Could not load First Light")
        require_clean_editor()

    existing = [a for a in actors.get_all_level_actors() if isinstance(a, unreal.BHArmoredThreat)
                and (str(a.get_persistence_id()) == THREAT_ID or a.actor_has_tag(TAG))]
    if existing:
        if len(existing) != 1 or str(existing[0].get_persistence_id()) != THREAT_ID or not existing[0].actor_has_tag(TAG):
            raise RuntimeError("Review existing First Light threat IDs and tags before authoring")
        unreal.log("[FirstLight ArmoredThreat] Existing threat preserved")
        return True

    with unreal.ScopedEditorTransaction("Place First Light armored threat"):
        actor = actors.spawn_actor_from_class(unreal.BHArmoredThreat, LOCATION, ROTATION)
        if not actor:
            raise RuntimeError("Could not create armored threat")
        actor.set_actor_location_and_rotation(LOCATION, ROTATION, False, True)
        actor.set_actor_label("FirstLight Armored Threat")
        actor.tags = list(actor.tags) + [unreal.Name(TAG)]
        actor.set_editor_property("persistence_id", unreal.Name(THREAT_ID))
    if (actor.get_actor_location() - LOCATION).length() > .1 or not levels.save_current_level():
        raise RuntimeError("Check threat placement or save")
    unreal.log("[FirstLight ArmoredThreat] Authored %s at %s" % (THREAT_ID, LOCATION))
    return True


if __name__ == "__main__":
    main()

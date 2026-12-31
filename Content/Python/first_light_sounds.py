"""Bind the locally licensed First Light cues in the Unreal 5.9 editor.

Run after first_light_patrol. The level owns one optional component. None
of the clips, weapon classes or project sound defaults are modified.
"""
from datetime import datetime, timezone
from hashlib import sha256
import json
from pathlib import Path
import shutil

import unreal as ue

import dress_first_light_fab as level
import first_light_drops as drops
import first_light_patrol as patrol
from import_first_light_fab import require_clean_editor

RIFLE = "/Game/FreeWeaponSFX/Wav/AssaultRifle/"
LATCH = ("/Game/Latches_Mechanical_Locking_Unlocking_SFX_Pack1/Wave/48kHz-24/"
         "Latches_Mechanical_Lock_Unlock_SFX__")
CUES = {
    "shots": tuple(RIFLE + f"Gunshots/sfx_wpn_ar_gunshot_{n:02}" for n in (1, 2, 3)),
    "indoor_tail": RIFLE + "Gunshots/sfx_wpn_ar_tail_01",
    "outdoor_tail": RIFLE + "Gunshots/sfx_wpn_ar_tail_02",
    "reload_steps": tuple(RIFLE + "Reload/sfx_wpn_ar_reload_" + step for step in
                          ("01_magOut", "02_magDraw", "03_magIn")),
    "empty_click": LATCH + "2_",
    "denied": LATCH + "99_",
    "release": LATCH + "43_",
    "open_latch": LATCH + "8_",
    "close_latch": LATCH + "241_",
}


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def _wave(path):
    clip = ue.load_asset(path)
    check(isinstance(clip, ue.SoundWave) and clip.get_editor_property("duration") > 0 and
          not clip.get_editor_property("looping") and clip.get_editor_property("num_channels") == 2 and
          clip.get_editor_property("sample_rate") == (44100 if path.startswith(RIFLE) else 48000),
          "Check the source clip " + path)
    return clip


def clips():
    return {slot: [_wave(p) for p in cue] if isinstance(cue, tuple) else _wave(cue)
            for slot, cue in CUES.items()}


def _start():
    starts = [a for a in level.actors() if isinstance(a, ue.PlayerStart) and a.actor_has_tag("BH_Auto_FirstLight")]
    check(len(starts) == 1 and starts[0].get_actor_label() == "FL_PlayerStart", "Check the First Light start")
    return starts[0]


def verify(start):
    banks = start.get_components_by_class(ue.BHFirstLightSounds)
    check(len(banks) == 1, "Expected a single sound component")
    for key, expected in clips().items():
        value = banks[0].get_editor_property(key)
        check((list(value) if isinstance(expected, list) else value) == expected, "Check " + key)
    return CUES


def inspect(original_backup):
    report = patrol.inspect(original_backup)
    report["sounds"] = verify(_start())
    return report


def preview(original_backup):
    require_clean_editor()
    patrol.inspect(original_backup)
    start = _start()
    check(not start.get_components_by_class(ue.BHFirstLightSounds), "Preserving existing sound references")
    waves = clips()
    folder = level.SAVED / datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S%fZ")
    folder.mkdir(parents=True, exist_ok=False)
    backup = Path(shutil.copy2(level.FILE, folder / level.FILE.name))
    digest = sha256(backup.read_bytes()).hexdigest()
    check(digest == sha256(level.FILE.read_bytes()).hexdigest(), "Backup mismatch")
    state = drops._snapshot()
    audit = {"hash": digest, "original": str(Path(original_backup).resolve()), "state": state}
    (folder / "sound-before.json").write_text(json.dumps(audit), encoding="utf-8")
    ue.log("First Light sound backup " + str(folder))
    with ue.ScopedEditorTransaction("Bind local First Light sound cues"):
        start.modify()
        subsystem = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
        data = ue.SubobjectDataBlueprintFunctionLibrary
        handles = subsystem.k2_gather_subobject_data_for_instance(start)
        parent = next(h for h in handles if data.get_object(data.get_data(h)) == start)
        options = ue.AddNewSubobjectParams(parent_handle=parent, new_class=ue.BHFirstLightSounds)
        handle, err = subsystem.add_new_subobject(options)
        bank = data.get_object(data.get_data(handle))
        check(bank and bank.get_owner() == start, "Could not attach sound references " + str(err))
        bank.modify()
        for slot, value in waves.items():
            bank.set_editor_property(slot, value)
    check(state == drops._snapshot(), "Other level change")
    return {"folder": str(folder), "map": inspect(original_backup), "hash": digest}


def save_preview(directory):
    folder = Path(directory).resolve()
    check(folder.parent == level.SAVED.resolve(), "Unexpected backup directory")
    audit = json.loads((folder / "sound-before.json").read_text(encoding="utf-8"))
    check(audit["hash"] == sha256(level.FILE.read_bytes()).hexdigest() ==
          sha256((folder / level.FILE.name).read_bytes()).hexdigest(), "Edited level or backup")
    check(not ue.get_editor_subsystem(ue.LevelEditorSubsystem).is_in_play_in_editor(), "Stop PIE")
    check(audit["state"] == drops._snapshot(), "Other level change")
    report = inspect(audit["original"])
    check(not ue.EditorLoadingAndSavingUtils.get_dirty_content_packages() and
          [p.get_name() for p in ue.EditorLoadingAndSavingUtils.get_dirty_map_packages()] == [level.MAP],
          "Expected only the First Light preview")
    check(ue.get_editor_subsystem(ue.LevelEditorSubsystem).save_current_level(), "Level save failed")
    report.update(prior=audit["hash"], saved=sha256(level.FILE.read_bytes()).hexdigest())
    check(report["prior"] != report["saved"], "No map change")
    (folder / "sound-saved.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report

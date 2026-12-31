"""Measure the two First Light PIE views without changing play or game settings."""

import csv
import math
from pathlib import Path
from statistics import mean

import unreal as ue


def validate_play(size=(1280, 720), guest_size=None):
    """Check requested client dimensions in a settled listen or dedicated pair."""
    rows = []
    servers = 0
    for world in ue.EditorLevelLibrary.get_pie_worlds(True):
        players = ue.GameplayStatics.get_all_actors_of_class(world, ue.BHCharacter)
        if not players:
            continue
        if not world.get_name().endswith("L_FirstLight_Graybox") or len(players) != 2:
            raise RuntimeError("Wait until both First Light players have joined")
        servers += int(any(p.has_authority() for p in players))
        for player in players:
            if not player.is_locally_controlled():
                continue
            host = player.has_authority()
            expected = size if host or guest_size is None else guest_size
            view = ue.WidgetLayoutLibrary.get_viewport_size(world)
            actual = (round(view.x), round(view.y))
            role = "Host" if host else "Client"
            # Window borders can account for two pixels in the 720p preset.
            if len(expected) != 2 or any(abs(a - b) > 2 for a, b in zip(actual, expected)):
                raise RuntimeError(f"{role} requested {expected}, got {actual}")
            rows.append((role, actual))
    if len(rows) != 2 or servers != 1:
        raise RuntimeError(f"Expected a server with two local views in PIE, found {servers}, {rows}")
    return sorted(rows)


def summarize(filename):
    """Read a completed UE 5.9 CSV profile. Frame times cover the whole editor."""
    if Path(filename).name != filename or not filename.endswith(".csv"):
        raise ValueError("Use the CSV filename from Saved/Profiling/CSV")
    root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))
    with (root / "Profiling" / "CSV" / filename).open(encoding="utf-8-sig", newline="") as stream:
        rows = list(csv.reader(stream))
    if len(rows) < 4 or rows[-1][:2] != ["[HasHeaderRowAtEnd]", "1"]:
        raise ValueError("Expected a finished profile with a final header")
    # During a run the profiler can append columns for new timing events.
    # The final header includes them. Existing columns must keep their indices.
    header = rows[-2]
    if not rows[0] or header[:len(rows[0])] != rows[0]:
        raise ValueError("The profiler changed the column order")

    def column(name):
        index = header.index(name)
        if any(len(row) <= index for row in rows[1:-2]):
            raise ValueError(f"Missing {name} in the frame data")
        return [float(row[index]) for row in rows[1:-2]]

    def p95(values):
        return round(sorted(values)[math.ceil(0.95 * len(values)) - 1], 2)

    frames = column("FrameTime")
    gpu = column("GPUTime")
    memory = zip(column("GPUMem/LocalBudgetMB"), column("GPUMem/LocalUsedMB"))
    # Memory is sampled less frequently than frame time. A zero pair means
    # no sample, even on a frame where the GPU spent hundreds of milliseconds.
    samples = [(limit, used) for limit, used in memory if limit > 0 and used > 0]
    if min(frames) <= 0 or not samples or max(gpu) <= 0:
        raise ValueError("Frame, GPU and local memory counters are required")
    free = [limit - used for limit, used in samples]
    return {
        "file": filename,
        "frames": len(frames),
        "seconds": round(sum(frames) / 1000, 2),
        "fps": round(1000 / mean(frames), 2),
        "frame_p95_ms": p95(frames),
        "gpu_p95_ms": p95(gpu),
        "game_p95_ms": p95(column("GameThreadTime")),
        "frames_over_50_ms": sum(t > 50 for t in frames),
        "peak_local_mib": round(max(used for _, used in samples)),
        "min_free_mib": round(min(free)),
        "over_budget": sum(value < 0 for value in free),
        "memory_samples": len(samples),
    }

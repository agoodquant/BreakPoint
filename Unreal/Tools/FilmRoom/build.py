"""Build the offline film player from the two 60 fps movies and match logs."""

import argparse
import base64
import csv
from enum import IntEnum
import json
from pathlib import Path
import subprocess
from itertools import pairwise

HERE = Path(__file__).resolve().parent
PLAYERS = (
    "Nico Vale", "Malik Dossou", "Jonas Kern", "Luca Berni", "Teo Costa", "Ivo Salas",
    "Ren Aoki", "Pau Rios", "Andre Ellis", "Marc Noel", "Felix Lind", "Aron Reid",
)
SINGLE_BACKHAND = {0, 4, 9}
# Key order must match the edit. The five chapter stops and cover refer to
# shot numbers, so a longer serve routine changes no editorial time codes.
RALLIES = {
    32: ([1, 5, 7, 9, 10], 9),
    36: ([1, 3, 4, 5, 6], 5),
    39: ([1, 3, 5, 6, 7], 7),
    1: ([1, 3, 22, 23, 24], 23),
}
FEATURED = {
    3: 1, 4: 3, 6: 3, 41: 4, 33: 7, 34: 9, 35: 10,
    37: 4, 38: 5, 40: 7, 42: 23, 43: 24,
}
# The pass and volley are so close together they share a slow-motion shot.
ANGLES = {
    32: {7: 33, 9: 34, 10: 35},
    36: {4: 37, 5: 38},
    39: {6: 40, 7: 40},
    1: {3: 4, 23: 42, 24: 43},
}


class Stroke(IntEnum):
    # ReelDirector writes the numeric Harbour::Stroke from Flight.h.
    Drive = 0
    Slice = 1
    Lob = 2
    Drop = 3
    Topspin = 4
    KickSlice = 5


def describe(hit):
    stroke, wing, athlete = Stroke(hit["stroke"]), hit["wing"], hit["player"]
    if wing not in (0, 1, 2) or not 0 <= athlete < len(PLAYERS):
        raise ValueError(f"Unknown side {wing} or player {athlete}")
    side = ("", "Forehand", "Backhand")[wing]
    if not wing:
        serves = {Stroke.Drive: "Flat", Stroke.Slice: "Slice",
                  Stroke.Topspin: "Kick", Stroke.KickSlice: "Kick slice"}
        if stroke not in serves:
            raise ValueError(f"Invalid serve type {stroke.name}")
        return serves[stroke] + " serve"
    if hit["smash"]:
        return "Overhead"
    if hit["volley"]:
        shape = {Stroke.Lob: " lob", Stroke.Drop: " drop"}.get(stroke, "")
        return side + shape + " volley"
    if stroke == Stroke.Slice:
        return side + " slice"
    if stroke == Stroke.Lob:
        return side + " lob"
    if stroke == Stroke.Drop:
        return "Drop shot"
    if wing == 2:
        return ("One-handed" if athlete in SINGLE_BACKHAND else "Two-handed") + " backhand"
    return "Topspin forehand" if stroke == Stroke.Topspin else "Flat forehand"


def reading(hit):
    # Each output frame ends on the second of two 120 Hz ticks.
    return dict(when=hit["tick"] // 2, n=hit["hit"], name=PLAYERS[hit["player"]],
                kind=describe(hit), wing=hit["wing"], speed=hit["kmh"], spin=hit["rpm"],
                height=hit["height_cm"], net=hit["net_cm"], lead=hit["prep_ms"],
                target=hit["goal_ms"], block=hit["blocked"], rise=hit["rise"], end=hit["side"])


def prepare_notes(notes, balls, contacts, slow):
    values = [{} for _ in range(balls[-1]["n"] + 1)]
    last = 0
    for hit, record in zip(balls, contacts, strict=True):
        # Use the 120 Hz log before rounding either contact to a video frame.
        # A slow-motion recording stretches that time base by its slowdown.
        tick = record["tick"]
        values[hit["n"]] = dict(hit, metres=hit["net"] / 100, elevation=hit["height"] / 100,
                                gap=(tick - last) / (120 * slow))
        last = tick
    return [text.format(*values) for text in notes]


def chapter(root, number, start, guide):
    path = root / f"{number:02d}-60"
    count, fps, ticks, events = map(int, (path / "Frames.txt").read_text().split())
    if fps != 60 or min(count, ticks, events) <= 0:
        raise ValueError(f"Expected a completed 60 fps recording in {path}")
    with (path / "Contacts.csv").open(encoding="utf-8-sig", newline="") as source:
        contacts = [{k: int(v) for k, v in row.items()} for row in csv.DictReader(source)]
    balls = [reading(hit) for hit in contacts]
    hits = [ball["when"] for ball in balls]
    shots = {ball["n"]: ball for ball in balls}
    if (not hits or hits != sorted(set(hits)) or hits[0] < 0 or hits[-1] >= count
            or len(shots) != len(balls) or any(b <= a for a, b in pairwise(shots))):
        raise ValueError(f"Invalid sequence of impacts in {path}")
    clip = dict(guide, id=number, start=start, count=count, sim=ticks, balls=balls,
                hits=hits, angles=[], trim=False, freeze=0)
    clip["notes"] = prepare_notes(clip["notes"], balls, contacts, clip["slow"])
    if number in RALLIES:
        markers, featured = RALLIES[number]
        frames = [shots[i]["when"] for i in markers]
        clip.update(primary=0, segment="rally", impact=hits[-1], cover=shots[featured]["when"])
    else:
        index = FEATURED[number]
        hit = shots[index]
        contact = next(c for c in contacts if c["hit"] == index)
        if PLAYERS[contact["player"]] != guide["player"] or contact["tick"] % 2 != 1:
            raise ValueError(f"Wrong hitter or impact falls between video frames in {path}")
        mark = hit["when"]
        offsets = clip.pop("offsets")
        frames = [mark + delta for delta in offsets]
        clip.update(primary=offsets.index(0), segment="stroke", impact=mark, cover=mark)
    if not (len(clip["notes"]) == len(clip["phases"]) == len(frames) == 5
            and frames == sorted(set(frames)) and 0 <= frames[0] <= frames[-1] < count):
        raise ValueError(f"Check the five coaching cues in chapter {number}")
    clip["frames"] = frames
    return clip, {h["hit"]: h for h in contacts}


def link(a, b, tab, index, number):
    src = next(x for x in a["balls"] if x["n"] == number)
    dst = next(x for x in b["balls"] if x["n"] == number)
    a["angles"].append(dict(tab=tab, index=index, at=src["when"], frame=dst["when"],
                            number=number, description=dst["name"] + " · " + dst["kind"]))


MOTION_COLUMNS = ("racket_kmh", "path_deg", "separation_deg", "right_lead_cm", "hips_cm", "run_dm_s")


def attach_movement(chapters, source):
    """Accept solved readings only for the exact close-up they describe."""
    by_clip = {clip["id"]: [] for clip in chapters}
    with source.open(encoding="utf-8-sig", newline="") as f:
        for row in csv.DictReader(f):
            sample = {k: int(v) for k, v in row.items()}
            key = sample["clip"]
            if key not in by_clip:
                raise ValueError(f"Unexpected motion clip {key}")
            by_clip[key].append(sample)

    tracks = {}
    for clip in chapters:
        key = clip["id"]
        rows = by_clip[key]
        if len(rows) != clip["count"]:
            raise ValueError(f"Wrong frame count in motion clip {key}")
        featured = FEATURED[key]
        hitter = next(b for b in clip["balls"] if b["n"] == featured)
        for i, row in enumerate(rows):
            if (row["frame"] != i or row["slow"] != clip["slow"]
                    or not 0 <= row["player"] < len(PLAYERS)
                    or PLAYERS[row["player"]] != hitter["name"]):
                raise ValueError(f"Movement out of sync in clip {key} at frame {i}")
            if row["hit"] != (featured if i == clip["impact"] else 0):
                raise ValueError(f"Wrong movement contact in clip {key} at frame {i}")
            if row["hit"] and (row["kmh"], row["rpm"], row["height_cm"]) != (
                    hitter["speed"], hitter["spin"], hitter["height"]):
                raise ValueError(f"Movement strike differs from video log in clip {key}")
            if (row["racket_kmh"] < 0 or abs(row["path_deg"]) > 90
                    or not 0 <= row["separation_deg"] <= 180
                    or row["hips_cm"] <= 0 or row["run_dm_s"] < 0):
                raise ValueError(f"Invalid movement in clip {key} at frame {i}")
        tracks[key] = {name: [r[name] for r in rows] for name in MOTION_COLUMNS}
    for clip in chapters:
        clip["motion"] = tracks[clip["id"]]


def build_collections(root, motion=None):
    guides = json.loads((HERE / "guide.json").read_text(encoding="utf-8"))
    logs = {}

    def movie(name, label, filename, order):
        start, clips = 0, []
        for number in order:
            clip, logs[number] = chapter(root, number, start, guides[str(number)])
            clips.append(clip)
            start += clip["count"]
        return dict(name=name, label=label, file=filename, frames=start, clips=clips)

    live = movie("Court level", "Full points", "CourtLevel.mp4", RALLIES)
    slow = movie("Slow motion", "Up close", "FollowThrough.mp4", FEATURED)
    if motion:
        attach_movement(slow["clips"], motion)
    for i, point in enumerate(live["clips"]):
        main = point["id"]
        for shot, other in ANGLES[main].items():
            # Only the clock varies with the camera and playback speed.
            a, b = logs[main][shot], logs[other][shot]
            if {**a, "tick": 0} != {**b, "tick": 0}:
                raise ValueError(f"Shot {shot} differs in recordings {main} and {other}")
            j = list(FEATURED).index(other)
            angle = slow["clips"][j]
            link(point, angle, 1, j, shot)
            link(angle, point, 0, i, shot)
    return [live, slow]


def verify_streams(ffmpeg, movie, frames):
    # Require both a video and a sound track. Count packets without
    # decoding the full movie or relying on a rounded MP4 duration.
    progress = subprocess.check_output([
        ffmpeg, "-nostdin", "-hide_banner", "-loglevel", "error",
        "-nostats", "-progress", "pipe:1", "-i", str(movie),
        "-map", "0:v:0", "-map", "0:a:0", "-c", "copy", "-f", "null", "-",
    ], text=True)
    fields = dict(line.split("=", 1) for line in progress.splitlines() if "=" in line)
    seconds = int(fields["out_time_us"]) / 1_000_000
    if int(fields["frame"]) != frames or abs(seconds - frames / 60) > .1:
        raise ValueError(f"Expected {frames} frames at 60 fps in {movie}")


def poster(ffmpeg, movie, frame):
    jpeg = subprocess.check_output([
        ffmpeg, "-nostdin", "-hide_banner", "-loglevel", "error",
        "-ss", f"{frame / 60:.9f}", "-threads", "2", "-i", str(movie),
        "-filter_threads", "1", "-vf", "scale=352:-2:flags=lanczos",
        "-frames:v", "1", "-c:v", "mjpeg", "-q:v", "3", "-threads", "1",
        "-f", "image2pipe", "pipe:1",
    ])
    if not (jpeg.startswith(b"\xff\xd8") and jpeg.endswith(b"\xff\xd9")):
        raise ValueError(f"Could not extract frame {frame} from {movie}")
    return "data:image/jpeg;base64," + base64.b64encode(jpeg).decode("ascii")


def read_asset(name):
    return (HERE / name).read_text(encoding="utf-8").strip()


def page(films):
    movies = json.dumps(films, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    return (read_asset("player.html.in").replace("{{styles}}", read_asset("room.css"))
            .replace("{{controller}}", read_asset("player.js")).replace("{{films}}", movies))


def make_room(root, directory, ffmpeg, motion=None):
    films = build_collections(root, motion)
    for group in films:
        movie = directory / group["file"]
        if not movie.is_file():
            raise FileNotFoundError(movie)
        verify_streams(ffmpeg, movie, group["frames"])
        for clip in group["clips"]:
            clip["poster"] = poster(ffmpeg, movie, clip["start"] + clip["cover"])
        print(f"{movie.name} · {group['frames']} frames · {len(group['clips'])} chapters")
    return films


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("logs", type=Path, help="Saved/Film directory from CaptureWindows")
    cli.add_argument("movies", type=Path, help="directory containing the two edited MP4 files")
    cli.add_argument("--ffmpeg", default="ffmpeg", help="path to the FFmpeg executable")
    cli.add_argument("--motion", type=Path, help="optional CSV exported by Measure.cmd")
    args = cli.parse_args()
    films = make_room(args.logs.resolve(), args.movies.resolve(), args.ffmpeg, args.motion)
    destination = args.movies / "FilmRoom.html"
    with destination.open("x", encoding="utf-8") as output:
        output.write(page(films))
    print(destination)


if __name__ == "__main__":
    main()

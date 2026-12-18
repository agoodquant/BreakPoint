"""Sequence unmodified Unreal frames with the match recorder's stereo output.

Run Blender 4.5 in background mode with --python assemble_film.py --
followed by Saved/Film, the output mp4, fps and the desired clip numbers.
"""
import struct
import sys
import wave
from pathlib import Path

import bpy


def image_size(path):
    with path.open("rb") as image:
        header = image.read(26)
    if header[:8] == b"\x89PNG\r\n\x1a\n" and len(header) >= 24:
        return struct.unpack_from(">II", header, 16)
    if header[:2] == b"BM" and len(header) == 26:
        width, height = struct.unpack_from("<ii", header, 18)
        return width, abs(height)
    raise ValueError(f"Unknown image format in {path}")


def first_frame(folder):
    files = [folder / f"BP000000.{ext}" for ext in ("png", "bmp")]
    available = [file for file in files if file.is_file()]
    if len(available) != 1:
        raise ValueError(f"Expected one PNG or BMP sequence in {folder}")
    return available[0]


def add_clip(strips, folder, start, fps, dimensions):
    count, rate, ticks, cues = map(int, (folder / "Frames.txt").read_text().split())
    if rate != fps or count < 1 or ticks <= 0 or cues <= 0:
        raise ValueError(f"Invalid recording in {folder}")
    extension = first_frame(folder).suffix
    frames = [folder / f"BP{i:06d}{extension}" for i in range(count)]
    for path in frames:
        if image_size(path) != dimensions:
            raise ValueError(f"Invalid frame {path}")
    track = folder / "Match.wav"
    with wave.open(str(track), "rb") as source:
        if (source.getnchannels(), source.getsampwidth()) != (2, 2):
            raise ValueError("Expected stereo 16-bit PCM")
        seconds = source.getnframes() / source.getframerate()
        if abs(seconds - count / fps) > 1 / source.getframerate():
            raise ValueError(f"Audio drift in {folder}")
    film = strips.new_image(folder.name, str(frames[0]), 2, frame_start=start)
    for frame in frames[1:]:
        film.elements.append(frame.name)
    film.frame_final_duration = count
    film.colorspace_settings.name = "sRGB"
    sound = strips.new_sound(f"{folder.name} court", str(track), 1, frame_start=start)
    sound.frame_final_duration = count
    print(f"BREAKPOINT_FILM {folder.name}: {count} frames, {cues} cues, {seconds:.3f}s")
    return start + count


def render(root, result, fps, order):
    if not order or result.suffix.lower() != ".mp4":
        raise ValueError("Specify the mp4 path, fps and one or more clips")
    folders = [root / f"{i:02d}-{fps:02d}" for i in order]
    dimensions = image_size(first_frame(folders[0]))

    scene = bpy.context.scene
    scene.view_settings.view_transform = "Standard"
    config = scene.render
    config.resolution_x, config.resolution_y = dimensions
    config.resolution_percentage = 100
    config.fps, config.fps_base = fps, 1
    config.use_sequencer = True
    config.image_settings.file_format = "FFMPEG"
    config.ffmpeg.format = "MPEG4"
    config.ffmpeg.codec = "H264"
    config.ffmpeg.constant_rate_factor = "HIGH"
    config.ffmpeg.ffmpeg_preset = "GOOD"
    config.ffmpeg.gopsize = fps
    config.ffmpeg.audio_codec = "AAC"
    config.ffmpeg.audio_bitrate = 192
    config.ffmpeg.audio_mixrate = 44100
    config.ffmpeg.audio_channels = "STEREO"
    config.filepath = str(result)
    scene.frame_start = start = 1
    strips = scene.sequence_editor_create().strips
    for folder in folders:
        start = add_clip(strips, folder, start, fps, dimensions)
    scene.frame_end = start - 1
    scene.frame_set(1)
    result.parent.mkdir(exist_ok=True, parents=True)
    if "FINISHED" not in bpy.ops.render.render(animation=True):
        raise RuntimeError("Encoding failed")
    check = bpy.data.movieclips.load(str(result))
    if tuple(check.size) != dimensions or abs(check.frame_duration - scene.frame_end) > 1:
        raise ValueError(f"Output {tuple(check.size)}, {check.frame_duration} frames")
    print(f"BREAKPOINT_FILM PASS {check.frame_duration} frames, {dimensions}, {result}")


if __name__ == "__main__":
    source, out, rate, *clips = sys.argv[sys.argv.index("--") + 1:]
    render(Path(source).resolve(), Path(out).resolve(), int(rate), list(map(int, clips)))

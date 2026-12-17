"""Prepare the CC0 crowd bed used by SampleRack. All play remains offline."""
import hashlib
import io
import urllib.request
import wave
from pathlib import Path

# "Crowd Cheer", FoolBoyMedia, CC0 1.0
# https://freesound.org/people/FoolBoyMedia/sounds/397434/
# Downloadable mono WAV and license at https://slapalert.com/sounds/crowd-cheer
url = "https://slapalert.com/assets/sounds/crowd-cheer.6e012071.wav"
digest = "6e012071a617d891a67d7f0a81e88b52bb7f42495e4c31e1152108bc456e9731"
project = Path(__file__).resolve().parents[1]
cache = project / "Saved" / "Delivery" / "Field" / Path(url).name
if not cache.exists():
    cache.parent.mkdir(exist_ok=True, parents=True)
    cache.write_bytes(urllib.request.urlopen(url, timeout=20).read(500000))
source = cache.read_bytes()
if hashlib.sha256(source).hexdigest() != digest:
    raise ValueError("Unexpected source file, check the recording and license")
with wave.open(io.BytesIO(source), "rb") as clip:
    if clip.getparams()[:4] != (1, 2, 44100, 198450):
        raise ValueError("Expected 44.1 kHz mono PCM")
    (project / "Content" / "Match" / "Stand.bin").write_bytes(clip.readframes(clip.getnframes()))

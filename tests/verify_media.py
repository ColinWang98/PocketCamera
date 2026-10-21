"""Build fixtures with production container headers; validate with real decoders.

Run after compiling tests/media_fixture.cpp to .cache/media_fixture.exe.
Dependencies: Pillow and imageio-ffmpeg (test tools only).
"""
from pathlib import Path
import subprocess
import wave
from PIL import Image
import imageio_ffmpeg

root = Path(__file__).resolve().parents[1]
cache = root / ".cache"
cache.mkdir(exist_ok=True)
Image.new("RGB", (320, 240), (45, 100, 180)).save(cache / "frame.jpg", quality=80)
subprocess.run([
    str(cache / "media_fixture.exe"), str(cache / "frame.jpg"),
    str(cache / "test.avi"), str(cache / "test.wav"),
], check=True)
subprocess.run([
    imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-i", str(cache / "test.avi"),
    "-f", "null", "-",
], check=True)
with wave.open(str(cache / "test.wav")) as recording:
    assert (recording.getnchannels(), recording.getsampwidth(),
            recording.getframerate(), recording.getnframes()) == (1, 2, 16000, 16000)
print("PASS: FFmpeg decoded MJPEG AVI; standard wave reader validated PCM WAV")

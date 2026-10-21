"""Validate production AVI audio headers using FFmpeg's independent demuxer/decoders."""
from pathlib import Path
import subprocess

import imageio_ffmpeg
from PIL import Image

root = Path(__file__).resolve().parents[1]
cache = root / ".cache"
cache.mkdir(exist_ok=True)
frame = cache / "av-frame.jpg"
clip = cache / "test-av.avi"
expected = cache / "av-expected.pcm"
Image.new("RGB", (320, 240), (45, 100, 180)).save(frame, quality=90)
subprocess.run([str(cache / "av_fixture.exe"), str(frame), str(clip), str(expected)], check=True)
ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()

def decode(*args):
    return subprocess.run([ffmpeg, "-v", "error", "-i", str(clip), *args, "-"],
                          check=True, capture_output=True).stdout

video = decode("-map", "0:v:0", "-fps_mode", "passthrough", "-pix_fmt", "rgb24", "-f", "rawvideo")
assert len(video) == 5 * 320 * 240 * 3, "Expected exactly five decoded 320x240 frames"
for frame_number in range(5):
    pixel = video[frame_number * 320 * 240 * 3:][:3]
    assert all(abs(actual - wanted) <= 5 for actual, wanted in zip(pixel, (45, 100, 180)))
audio = decode("-map", "0:a:0", "-acodec", "pcm_s16le", "-f", "s16le")
assert len(audio) == 16000 * 2, "Expected exactly 16,000 mono 16-bit samples"
assert audio == expected.read_bytes(), "PCM samples changed during AVI mux/demux"
assert any(audio), "Audio fixture must contain an audible tone"
progress = subprocess.run([ffmpeg, "-v", "error", "-i", str(clip), "-map", "0:v:0",
                           "-progress", "pipe:1", "-f", "null", "-"],
                          check=True, capture_output=True, text=True).stdout
assert "out_time_us=1000000" in progress, "Video duration must be one second"
for mode, wanted_pts in (("empty", [0, 2, 4]), ("empty-tail", [0, 2])):
    clip = cache / f"test-av-{mode}.avi"
    subprocess.run([str(cache / "av_fixture.exe"), str(frame), str(clip), str(expected), mode], check=True)
    checksums = decode("-map", "0:v:0", "-fps_mode", "passthrough", "-f", "framemd5").decode()
    assert "#tb 0: 1/5" in checksums
    pts = [int(line.split(",")[2]) for line in checksums.splitlines() if not line.startswith("#")]
    assert pts == wanted_pts, f"Dropped slots changed video timing: {pts}"
    audio = decode("-map", "0:a:0", "-acodec", "pcm_s16le", "-f", "s16le")
    assert audio == expected.read_bytes(), "Dropped frames must preserve all PCM audio"
print("PASS: FFmpeg decoded 5 MJPEG frames in 1s and 16,000 bit-exact PCM samples; empty AVI slots preserve 5fps timestamps and audio, including trailing gaps")

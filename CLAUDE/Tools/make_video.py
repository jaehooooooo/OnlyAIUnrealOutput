"""Builds the room-photo preview film from frames rendered by Tools/video.ps1.

    python Tools/make_video.py <frames dir> <output basename> [ffmpeg.exe]

The frames run from 4 s before the show to 5 s after it, at 30 fps. The soundtrack is the
show music plus the notes of the scripted audience (the same list as ApplyDemoPlucks in
HarmonyHUD.cpp), each played as loud as its Space key was held long.
"""
import os
import subprocess
import sys
import wave

import numpy as np

from harmony_common import BUILD

LEAD = 4.0      # seconds of idle before the show starts
TOTAL = 86.0
FPS = 30
# (show time, seconds held, note index into PLUCK_NOTES)
DEMO = [(36.4, 0.25, 3), (39.6, 0.70, 5), (43.0, 1.25, 4), (50.6, 0.45, 6), (54.2, 0.90, 5), (58.0, 1.30, 7)]


def read_wav(path):
    with wave.open(path, "rb") as w:
        assert w.getsampwidth() == 2
        rate, ch = w.getframerate(), w.getnchannels()
        data = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").astype(np.float64) / 32768.0
    data = data.reshape(-1, ch)
    if ch == 1:
        data = np.repeat(data, 2, axis=1)
    return rate, data


def main():
    frames, out = sys.argv[1], sys.argv[2]
    ffmpeg = sys.argv[3] if len(sys.argv) > 3 else "ffmpeg"
    audio_dir = os.path.join(BUILD, "audio")

    rate, show = read_wav(os.path.join(audio_dir, "Harmony_Show.wav"))
    mix = np.zeros((int(TOTAL * rate), 2))
    start = int(LEAD * rate)
    n = min(len(show), len(mix) - start)
    mix[start:start + n] += show[:n]
    for time, held, note in DEMO:
        strength = 0.35 + 0.65 * min(held / 1.2, 1.0)
        r2, pluck = read_wav(os.path.join(audio_dir, "Pluck_%02d.wav" % note))
        assert r2 == rate
        at = int((LEAD + time) * rate)
        n = min(len(pluck), len(mix) - at)
        mix[at:at + n] += pluck[:n] * 0.9 * (0.45 + 0.55 * strength)
    peak = float(np.abs(mix).max())
    if peak > 0.97:
        mix *= 0.97 / peak
    wav_path = out + "_audio.wav"
    with wave.open(wav_path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes((np.clip(mix, -1, 1) * 32767.0).astype("<i2").tobytes())
    print("soundtrack peak %.3f -> %s" % (peak, wav_path))

    pattern = os.path.join(frames, "frame_%05d.png")
    common = [ffmpeg, "-y", "-loglevel", "error", "-framerate", str(FPS), "-i", pattern, "-i", wav_path, "-shortest"]
    jobs = [
        (out + ".webm", ["-c:v", "libvpx-vp9", "-b:v", "0", "-crf", "30", "-row-mt", "1", "-cpu-used", "3",
                         "-pix_fmt", "yuv420p", "-c:a", "libopus", "-b:a", "160k"]),
        (out + ".mp4", ["-c:v", "mpeg4", "-q:v", "3", "-pix_fmt", "yuv420p", "-c:a", "libmp3lame", "-b:a", "192k",
                        "-movflags", "+faststart"]),
    ]
    for path, opts in jobs:
        code = subprocess.call(common + opts + [path])
        size = os.path.getsize(path) / 1e6 if os.path.exists(path) else 0.0
        print("%s  exit %d  %.1f MB" % (path, code, size))
    os.remove(wav_path)


if __name__ == "__main__":
    main()

"""Converts the game's WMA music to MS-ADPCM WAV for the C++ port, which has no WMA decoder.

    python tools/convert-music.py [GameData/Content/music]

Writes <name>.wav next to each <name>.wma (44.1 kHz stereo, about a quarter the size of 16-bit PCM). The C++ port's
SongReader plays the .wav in place of the .wma the Song .xnb names. Needs ffmpeg on PATH; existing .wav files that are
newer than their .wma are skipped.
"""
import os
import shutil
import subprocess
import sys


def main() -> int:
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    music = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "GameData", "Content", "music")
    ffmpeg = shutil.which("ffmpeg")
    if ffmpeg is None:
        print("ffmpeg not found on PATH", file=sys.stderr)
        return 1
    if not os.path.isdir(music):
        print(f"no such folder: {music}", file=sys.stderr)
        return 1

    converted = skipped = 0
    for name in sorted(os.listdir(music)):
        if not name.lower().endswith(".wma"):
            continue
        src = os.path.join(music, name)
        dst = os.path.splitext(src)[0] + ".wav"
        if os.path.exists(dst) and os.path.getmtime(dst) >= os.path.getmtime(src):
            skipped += 1
            continue
        cmd = [ffmpeg, "-hide_banner", "-loglevel", "error", "-y", "-i", src,
               "-c:a", "adpcm_ms", "-ar", "44100", "-ac", "2", dst]
        if subprocess.run(cmd).returncode != 0:
            print(f"failed: {name}", file=sys.stderr)
            return 1
        converted += 1
        print(f"{name} -> {os.path.basename(dst)} ({os.path.getsize(dst) // 1024} KiB)")
    print(f"{converted} converted, {skipped} up to date")
    return 0


if __name__ == "__main__":
    sys.exit(main())

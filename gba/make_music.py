"""Convert the game's MP3 tracks to 8-bit mono PCM for GBA DirectSound (music.bin + music.h).
13379 Hz = 224 samples per frame (timer 0 reload 65536 - 1254)."""
import subprocess, sys, os
RATE = 13379
TRACKS = ["flight-deck-protocol", "iron-orbit-clash", "sector-seven-breach", "hyper-drive-engagement", "vector-escape"]
here = os.path.dirname(os.path.abspath(__file__))
# MP3s live in the repo's top-level music/ folder; a local gba/music/ copy wins if present.
mdir = os.path.join(here, "music")
if not os.path.isdir(mdir): mdir = os.path.join(here, "..", "music")
blob = bytearray(); offs = []
for t in TRACKS:
    pcm = subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(mdir, t + ".mp3"), "-ac", "1", "-ar", str(RATE),
                          "-af", "loudnorm=I=-15:TP=-1.0:LRA=11", "-f", "s8", "-"], check=True, capture_output=True).stdout
    pcm = pcm[: len(pcm) // 4 * 4]
    # short fades so loops and restarts don't click
    pcm = bytearray(pcm)
    n = 400
    for i in range(n):
        for j in (i, len(pcm) - 1 - i):
            v = pcm[j] - 256 if pcm[j] > 127 else pcm[j]
            v = int(v * i / n)
            pcm[j] = v & 255
    offs.append((len(blob), len(pcm)))
    blob += pcm + bytes(4096)          # silence pad: a late frame never plays the next track
open(os.path.join(here, "music.bin"), "wb").write(blob)
with open(os.path.join(here, "music.h"), "w") as f:
    f.write("#pragma once\n#define MUSIC_N %d\n" % len(TRACKS))
    f.write("static const u32 track_off[MUSIC_N] = {%s};\n" % ",".join(str(o) for o, _ in offs))
    f.write("static const u32 track_len[MUSIC_N] = {%s};\n" % ",".join(str(l) for _, l in offs))
print("music bytes", len(blob))

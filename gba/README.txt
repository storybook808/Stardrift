Stardrift: Rogue Run (GBA edition, v3)

Build:  ./build.sh   (needs arm-none-eabi-gcc, python3 with no extra modules, and ffmpeg)
Music:  put the five MP3s from the web build's music/ folder (Stardrift-PWA.zip) into music/
        before the first build; make_music.py converts them to 8-bit 13379 Hz PCM (music.bin).
Art:    art.json holds the pixel art taken from the web build's index.html; make_gfx.py turns it into gfx.h.
Test:   test_harness.c drives the ROM headless with libmgba:
        gcc -O1 -o gbatest test_harness.c -lmgba && ./gbatest Stardrift.gba stardrift.elf shots [extra]

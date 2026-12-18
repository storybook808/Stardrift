Stardrift: Rogue Run (GBA edition, v3)

Build:  ./build.sh   (needs arm-none-eabi-gcc, python3 with no extra modules, and ffmpeg)
Music:  make_music.py reads the five MP3s from the repo's top-level music/ folder (or gba/music/
        if you made one); it converts them to 8-bit 13379 Hz PCM (music.bin).
Art:    art.json holds the pixel art taken from the web build's index.html; make_gfx.py turns it into gfx.h.
Cover:  cover.jpg is the square GBA cover (generated with Google Gemini, CC0 like the other art). For Delta
        on iPhone/iPad: long-press the game, choose Change Artwork, and pick the image.
Test:   test_harness.c drives the ROM headless with libmgba:
        gcc -O1 -o gbatest test_harness.c -lmgba && ./gbatest Stardrift.gba stardrift.elf shots [extra]

#!/bin/sh
# Builds Stardrift.gba. Needs arm-none-eabi-gcc, python3 and ffmpeg (for the music).
set -e
cd "$(dirname "$0")"
python3 make_gfx.py gfx.h
[ -f music.bin ] && [ -f music.h ] || python3 make_music.py
CFLAGS="-mcpu=arm7tdmi -mthumb -mthumb-interwork -O2 -ffreestanding -fno-builtin -Wall -Wno-misleading-indentation"
arm-none-eabi-gcc $CFLAGS -c main.c -o main.o
arm-none-eabi-gcc -mcpu=arm7tdmi -c crt0.s -o crt0.o
arm-none-eabi-gcc -mcpu=arm7tdmi -c music.s -o music.o
arm-none-eabi-gcc -mcpu=arm7tdmi -mthumb-interwork -nostartfiles -nostdlib -T gba.ld crt0.o main.o music.o -lgcc -o stardrift.elf
arm-none-eabi-objcopy -O binary stardrift.elf Stardrift.gba
python3 - <<'PY'
data = bytearray(open("Stardrift.gba", "rb").read())
chk = 0
for b in data[0xA0:0xBD]:
    chk = (chk - b) & 0xFF
data[0xBD] = (chk - 0x19) & 0xFF
while len(data) % 4: data.append(0)
open("Stardrift.gba", "wb").write(data)
print("ROM size:", len(data), "bytes")
PY
arm-none-eabi-size stardrift.elf

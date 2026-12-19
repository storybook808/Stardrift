# Stardrift: Rogue Run

![Stardrift: Rogue Run cover art](docs/cover.jpg)

A pixel-art, auto-firing space roguelike. Your ship fires on its own; you steer, collect scrap and XP, pick upgrades, and try to last until the Dreadnought arrives at 4:30, then push on in endless mode.

**[Play it in your browser](https://storybook808.github.io/Stardrift/)** (GitHub Pages).

It comes in two editions built from the same design:

- **Web (PWA):** a single `index.html` with no build step or frameworks. It plays with touch, keyboard, mouse or a game controller, and installs to an iPad or phone Home Screen to run fully offline.
- **Game Boy Advance:** a homebrew C port in [`gba/`](gba/) that runs in any GBA emulator or on real hardware from a flash cart.

## Features

- **4 ships** (Stardrift, Warden, Spark, Raven), each with its own starting weapon and stats, plus unlockable skins that fit any hull.
- **12 weapons and 6 passives**, with cross-weapon synergies (Cryo + Chain Zap, Plasma Wake + Missiles, Vortex + Mines/Nova, Orbiters + Razor Disc) and 12 evolutions: max a weapon, get its partner passive to Lv 2+, and open a supply crate.
- **Active dodging & flow:** a **thruster dash** with brief invulnerability, **near-miss grazing** on bullets and charging Darts to build Ultimate faster, and **Flow** kill streaks that boost fire rate and Ultimate charge.
- **Enemies, formations and bosses:** asteroids, splitters, hunting drones, shield drones, chargers and turrets, curated mini-wave formations, then the Mothership, the Hive Queen and the final Dreadnought.
- **Rerolls, banishes and skips** on level-up picks, plus **risk cards** that trade something now for power later or a bigger score multiplier.
- **Random events** of about 25 seconds, good or bad: Nebula, Ion Storm, Meteor Shower, Solar Wind, Salvage Field and Starfall.
- **Endless mode** after the Dreadnought: enemy HP, numbers, speed and shot speed keep climbing, with a boss every 1:30.
- **Hangar:** spend scrap between runs on permanent upgrades, with refunds.
- **Threat levels** for extra difficulty after your first win, plus 14 achievements.
- **Saves** that survive closing the app mid-run, with export and import on the web edition.

## Play the web edition

Play it at **https://storybook808.github.io/Stardrift/**, or open `index.html` from any static web server. Over plain `file://` the game runs, but the service worker (offline mode) needs `https:`.

### Install on an iPad or iPhone

1. Open https://storybook808.github.io/Stardrift/ in Safari. (A fork can host its own copy with **Settings → Pages → Deploy from a branch → `main` / `(root)`**.)
2. Tap **Share → Add to Home Screen**.
3. **Launch it once from the new icon while you are online,** so it can cache itself. After that it plays offline.

The Home Screen app keeps its own storage, separate from Safari, so progress does not carry over between the two.

### Controls

| | Touch | Keyboard | Controller |
|---|---|---|---|
| Move | Floating stick (drag anywhere) | WASD / arrows | Left stick / D-pad |
| Select | Tap | Space / Enter | Bottom face button |
| Back | Back button | X / Backspace | Right face button |
| Pause | Pause button | Esc / P | Start |
| Ultimate | Ultimate button | Q / Shift / L | Top face button / right bumper |
| Dash | Dash button | Space / X / C | Right/bottom face button / left bumper |

The stick can be set to floating, fixed left, fixed right or off in Settings, and the pause and action buttons can move to either side.

## Build the GBA edition

See [`gba/README.txt`](gba/README.txt). In short:

```sh
sudo apt install gcc-arm-none-eabi ffmpeg python3
./gba/build.sh                 # converts music/*.mp3 to 8-bit PCM, writes gba/Stardrift.gba
```

GBA controls: D-pad moves, B dashes, A selects / fires your ultimate (L or R also fires ultimate), START pauses. On level-up, B rerolls, L banishes and SELECT skips.

A headless test harness (`gba/test_harness.c`, needs `libmgba-dev`) drives the ROM through menus, weapons, bosses and a full win.

`gba/cover.jpg` is a square cover for the GBA edition, sized for emulator libraries such as Delta on iPhone and iPad. In Delta, long-press the game and choose **Change Artwork**, then pick the image.

Prebuilt ROMs are attached to [Releases](../../releases) rather than committed.

## Repository layout

```
index.html              the whole web game (JS, CSS and pixel art inline)
manifest.webmanifest    PWA manifest
sw.js                   offline service worker (bump CACHE on every release)
icon-*.png, apple-touch-icon.png
music/                  five MP3 tracks used by both editions
fonts/                  Silkscreen pixel font (served locally, SIL OFL in fonts/OFL.txt)
gba/                    Game Boy Advance port (C, linker script, asset converters, cover.jpg)
docs/                   cover art and the GitHub social preview image
.nojekyll               tells GitHub Pages to serve the files as-is
```

## Credits

- Game design, code and pixel art made with Claude (Anthropic). The sprites are drawn in code; no image generator was used for them.
- Cover art (`docs/` and the GBA cover `gba/cover.jpg`) generated with Google Gemini.
- Music generated with Google Gemini: *Flight Deck Protocol*, *Sector Seven Breach*, *Hyper-Drive Engagement*, *Vector Escape* and *Iron Orbit Clash*.
- Pixel font: [Silkscreen](https://fonts.google.com/specimen/Silkscreen) by Jason Kottke (SIL Open Font License, see [fonts/OFL.txt](fonts/OFL.txt)), bundled so the game never calls out to a font server.

### About AI-generated content

This game was made with AI tools. The code and in-game pixel art were made with Claude, and the cover art and all of the music were generated with Google Gemini. None of it is presented as solely human-made.

## License

- **Code:** [MIT](LICENSE). Copyright (c) 2026 storybook808.
- **Music and art:** [CC0 1.0](LICENSE-ASSETS), public domain. This covers `music/`, the cover art in `docs/` and `gba/cover.jpg`, the sprite art inside `index.html` and `gba/art.json`, and the icon PNGs. Use them for anything, with no credit needed.

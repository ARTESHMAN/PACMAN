# Pac-Man Deluxe v2.0 (Pure C99 / Raylib 5.5)

[![Language](https://img.shields.io/badge/Language-C99-blue.svg)](https://en.wikipedia.org/wiki/C99)
[![Library](https://img.shields.io/badge/Library-Raylib%205.5-red.svg)](https://www.raylib.com/)
[![Platforms](https://img.shields.io/badge/Platforms-Windows%20%7C%20Linux%20%7C%20macOS%20%7C%20Android-brightgreen.svg)](#downloads)

A polished, arcade-accurate **Pac-Man Deluxe** built **100% in C99** using **Raylib 5.5**, originally created as a Fundamentals of Programming (BP) project at Amirkabir University of Technology.

---

## Downloads (Windows `.exe` & Android `.apk`)

Every push to `main` automatically builds and publishes ready-to-run binaries via GitHub Actions:
- **GitHub Releases:** [`v2.0.0`](https://github.com/ARTESHMAN/PACMAN/releases/latest)
  - `PacManDeluxe-Windows.zip` — Windows `pacman.exe` + all assets
  - `pacman.exe` — Standalone static Windows executable
  - `PacManDeluxe.apk` — Signed Android APK (`arm64-v8a` + `armeabi-v7a`, Android 7.0+)

---

## What's New in v2.0

### Bug Fixes
- Fixed instant-death **ghost/player spawn overlaps** on Levels 2 and 3.
- Fixed **wrap tunnel teleporting** — Pac-Man and ghosts now glide smoothly out one side and enter the opposite side.
- Fixed **Pause `[M]` key conflict** (`M` now strictly toggles Mute everywhere; `Q` returns to menu).
- Fixed **`records.txt` parser** (handles legacy dates with spaces and sanitizes callsigns) and added **Android internal storage persistence**.
- Fixed oversized sprite VRAM usage (resizes large PNGs at load time for silky-smooth 60 FPS on phones).
- Zero compiler warnings under `-std=c99 -O2 -Wall -Wextra -Werror`.

### Gameplay & Classic Arcade AI
- **4 Verified Neon Mazes** (*Classic Labyrinth*, *Emerald Citadel*, *Synthwave Vaults*, *Crimson Reactor*) with distinct color themes, connected neon walls, and glowing pink ghost house gates.
- **Authentic Ghost AI Personalities:**
  - **Blinky (Red):** Direct chaser + *Cruise Elroy* speed boost as pellets run low.
  - **Pinky (Pink):** Ambusher targeting 4 tiles ahead of Pac-Man.
  - **Inky (Cyan):** Pincer vector AI using both Blinky and Pac-Man positions.
  - **Clyde (Orange):** Chases from afar, retreats to bottom-left corner when close.
- **Scatter / Chase Wave Cycle** + **Staggered Ghost Release** + **Frightened Mode** (ghosts immediately reverse and actively flee away, flashing white before recovery).
- **Responsive Controls:** Input buffering, corner-cut assist, instant 180° reversal, **hitstop**, **READY!** countdown, **dying animation**, and **level clear fireworks**.
- **Built-in Retro Arcade SFX:** Procedural PCM waveforms synthesized in pure C (`waka-waka`, power pellet, ghost crunch, bonus chime, 1UP, death warble, level clear fanfare).
- **Android-Ready Responsive UI:** Dynamic portrait/landscape layout with safe-area padding (zero clipping on notches/rounded screens), swipe gestures + neon D-Pad, tappable arcade callsign keyboard, and Android Back button support.

---

## Controls

| Action | Desktop | Android / Touch |
| :--- | :--- | :--- |
| Move | `W A S D` or Arrow Keys | On-screen D-Pad or Swipe anywhere |
| Pause / Resume | `P` or `ESC` | `II` button or Back button |
| Mute Audio | `M` | `M` button |
| Quit to Menu (Paused) | `Q` | `MAIN MENU` button |
| Fullscreen | `F11` | Automatic fullscreen immersive |

---

## Credits

- Music: *5 Chiptunes (Action)* by **Juhani Junkala (SubspaceAudio)** (CC0, OpenGameArt.org) and *Game Over (Diamond Dust)* (CC0, OpenGameArt.org).

## Build From Source

### Windows (MinGW-w64 + Raylib 5.5)
```bash
gcc -std=c99 -O2 -Wall -Wextra -Werror -mwindows -I<raylib>/include main.c -L<raylib>/lib -lraylib -lopengl32 -lgdi32 -lwinmm -lm -o pacman.exe
```

### Linux
```bash
gcc -std=c99 -O2 -Wall -Wextra main.c -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -o pacman
```

### macOS
```bash
gcc -std=c99 -O2 -Wall -Wextra main.c -lraylib -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo -o pacman
```

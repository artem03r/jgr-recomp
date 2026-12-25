# Jet Grind Radio: Recompiled

Native Windows PC port of **Jet Grind Radio** (Sega Dreamcast, USA `MK-51058 V1.005`), built with static recompilation on [`dreamcomp`](https://github.com/artem03r/dreamcomp).

> **No game data is included.** Supply your own USA Redump disc image (`.cue`, `.gdi`, or `.chd`, product code `MK-51058`, `1ST_READ.BIN` SHA-1 `dc0bda1431d97223885a22c68f7ddb3524757895`).

## Features
- **Vulkan renderer with internal resolution scaling (`1x`–`8x`)** — crisp cel-shaded visuals up to `5120x3840`.
- **True Hor+ widescreen (`16:9` / `21:9` / ultrawide)** — widened horizontal viewport and frustum culling with zero vertical FOV loss and zero pop-in.
- **Configurable HUD layout** — `Edges` pins points/health and timer cleanly to widescreen corners; `Center` preserves the 4:3 safe area.
- **Modern third-person camera** — Right-Stick / Mouse orbit (auto-yields on intros, demos, fixed cameras, and graffiti QTEs), camera-relative skating, optional `Decouple L-Trigger Camera Reset` (`Classic` vs `Decoupled`), optional `Vertical Camera` + `Invert Y`, and `Camera Zoom` presets (`0.72x` / `1.00x` / `1.32x` / `1.65x`).
- **Character Outline Thickness (`1x` / `2x` / `3x`)** — non-destructive half-split `-N` cel-outline extrusion (`0.095f` step) tuned for high internal resolutions.
- **Conflict-free WASD + Mouse preset** — `WASD` stick, `Arrows` D-Pad, `Space` A (jump), `Left Shift` B (dash), `Mouse L/R` X/Y, `Q`/`E` L/R, `Enter` Start.
- **Native `IdleWait` vsync skip (`0x8C224330`)** — lower CPU usage and tighter frame pacing (`60` FPS default native pacing, optional `Auto` / `120`).
- **Jet.net offline fail-out** — cleanly returns instead of jumping into un-recompiled `/sg_dpldr.bin`.

## Requirements
- Your own **Jet Grind Radio (USA, `MK-51058 V1.005`)** disc image.
- Windows 10/11 x64 with a Vulkan 1.3 capable GPU.

## Building from Source
1. Clone with submodules:
   ```powershell
   git clone --recursive https://github.com/artem03r/jgr-recomp.git
   ```
2. Verify and extract your disc image (never committed):
   ```powershell
   python dreamcomp/tools/dc.py setup . --disc "path/to/Jet Grind Radio (USA).cue"
   ```
3. Configure & build Release with `clang-cl` + Ninja inside a VS 2022 `vcvars64.bat` shell (with `VULKAN_SDK` set and `SDL3` installed).

## Technical Documentation & Roadmap
- [docs/GAME-INTERNALS.md](docs/GAME-INTERNALS.md) — verified SH-4 memory map, rendering, cameras, input, and VMU/graffiti notes.
- [docs/PLAN.md](docs/PLAN.md) — phase breakdown and v0.2.0 roadmap (custom graffiti PNG-to-VMU importer).

## License
Original port code and configuration in this repository are licensed under [LICENSE](LICENSE). Jet Grind Radio is copyright SEGA / Smilebit.

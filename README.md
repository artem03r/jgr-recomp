# Jet Grind Radio: Recompiled

Native Windows PC port of **Jet Grind Radio** (Sega Dreamcast, USA `MK-51058 V1.005`), built with static recompilation on [`dreamcomp`](https://github.com/artem03r/dreamcomp).

> **No game data is included.** Supply your own USA Redump disc image (`.cue`, `.gdi`, or `.chd`, product code `MK-51058`, `1ST_READ.BIN` SHA-1 `dc0bda1431d97223885a22c68f7ddb3524757895`).

## Status (Work in Progress)
- Boots cleanly to playable Shibuya-cho (Stage 1) with CRI ADX audio, modifier-volume shadows, and cel-shaded rendering.
- Internal resolution scaling (`1x`–`8x`) via Vulkan renderer.
- Native `IdleWait` vsync skip (`0x8C224330`).
- Jet.net online hand-off (`0x8C2A3AE6` -> `/sg_dpldr.bin`) safely disabled.
- Hor+ widescreen, HUD anchoring, character outline thickness, modern free-orbit camera, and `recomplauncher.json` are actively being tuned and verified.

## Requirements
- Your own **Jet Grind Radio (USA, `MK-51058 V1.005`)** disc image.
- Vulkan-capable GPU (Windows 10/11 x64).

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

## Technical Documentation
- [docs/GAME-INTERNALS.md](docs/GAME-INTERNALS.md) — verified SH-4 memory map, rendering, cameras, input, and VMU/graffiti notes.
- [docs/PLAN.md](docs/PLAN.md) — phase status and v0.2.0 roadmap.

## License
Original port code and configuration in this repository are licensed under [LICENSE](LICENSE). Jet Grind Radio is copyright SEGA / Smilebit.

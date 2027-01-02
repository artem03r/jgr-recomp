**[Visit the Jet Grind Radio game page](https://artem03r.github.io/jet-grind-radio.html)**

# Jet Grind Radio Recompiled

[![Get it on RecompLauncher](docs/screenshots/recomplauncher-badge.svg)](https://recomplauncher.com/)

A native Windows x64 PC port of Smilebit's Dreamcast classic: skate and tag Tokyo-to with true widescreen up to 21:9 and ultrawide, high-resolution Vulkan rendering with adjustable cel-shaded outline thickness and opt-in SMAA/SSAO/HD UI upscaling, modern twin-stick and mouse camera controls, live camera zoom, and clean-room mod and texture pack support.

| | |
| --- | --- |
| ![Shibuya gameplay in 16:9 widescreen](docs/screenshots/shibuya-16x9.jpg) | ![Free-orbit camera with 3x character outline thickness](docs/screenshots/orbit-outlines.jpg) |
| ![True 21:9 ultrawide gameplay](docs/screenshots/ultrawide-21x9.jpg) | ![Gum cutscene rendered at 3x internal resolution](docs/screenshots/gum-cutscene.jpg) |
| ![Shibuya Stage 1 with opt-in HD UI upscaling](docs/screenshots/shibuya-hd-ui.jpg) | ![Graphics tab with opt-in SMAA, SSAO, and HD UI upscaling](docs/screenshots/graphics-enhancements.jpg) |

> [!IMPORTANT]
> **No copyrighted game data is included in this repository or its releases.**
> Bring your own legally owned copy of **Jet Grind Radio** (USA, `MK-51058` V1.005) as a `.cue` + `.bin`, `.gdi`, or `.chd` disc image to play or build from source.

## Key features

- **True Hor+ widescreen (`16:9` / `21:9` / ultrawide)** — Expands the 3D view and frustum culling horizontally with zero vertical FOV loss and zero pop-in.
- **High-resolution Vulkan rendering** — Scale internal resolution from `1x` (480p) up to `8x` (3840p) with hardware-accelerated PowerVR2 rendering.
- **Adjustable character outline thickness** — Choose `1x` (stock Dreamcast), `2x` (medium), or `3x` (bold) ink outlines to keep the cel-shaded look crisp at high internal resolutions.
- **Configurable HUD layout** — Use **Edges** to pin health, points, and timer cleanly to widescreen corners, or **Center (4:3)** to preserve the original safe area.
- **Modern third-person camera** — Orbit with Right Stick or Mouse during active gameplay (automatically yields in intros, demos, fixed cameras, and graffiti sequences) with camera-relative skating. Toggle **Decouple L-Trigger Camera Reset** so spraying doesn't snap your free-orbit angle back, or switch to **Classic** Dreamcast camera behavior at any time.
- **Horizontal-locked camera & optional vertical look** — Vertical camera look starts **Off** by default to prevent accidental drift; enable **Vertical Camera** to unlock bounded pitch look and **Invert Y-axis**.
- **Live camera zoom** — Switch between **Close** (`0.72x`), **Default** (`1.00x`), **Far** (`1.32x`), and **Wide** (`1.65x`) in settings or cycle mid-session with `V` / `R3`.
- **Opt-in Graphics enhancements (default Off)** — Enable **SMAA 1x** anti-aliasing, depth-based **SSAO**, and clean-room **HD UI texture upscaling** live from the compact **Graphics** tab without changing stock rendering by default.
- **Crisp native pacing** — Runs at the original Dreamcast cadence (locked 30 FPS gameplay with no forced frame blending), plus selectable **Match display** or **Exact 59.94 Hz** frame timing.
- **RetroAchievements (Casual / Softcore mode, built in)** — The shared `dreamcomp` UI/runtime is included (off by default, zero network traffic when disabled, token-only sign-in, non-blocking unlock toasts) and ready once a matching `MK-51058` V1.005 hash is linked on RetroAchievements.
- **Jet.net offline fail-out** — Cleanly returns instead of hanging or attempting to load un-recompiled online browser components.
- **Built-in launcher, overlay & VMU saves** — Configure graphics, controls, and sound from the desktop launcher or live inside the game (`F1` / `Esc` / `Select`), with automatic VMU persistence and drop-in `mods/` and `textures/` folders.

## Quick start

### Option 1: RecompLauncher (Recommended)

Install and manage updates automatically through [RecompLauncher](https://recomplauncher.com/). The repository includes a verified [recomplauncher.json](recomplauncher.json) manifest configured to launch straight into the game (`"opens": "game"`) — point it at your USA `MK-51058` disc image and press Play.

### Option 2: Standalone release

1. Download the latest Windows x64 ZIP from [GitHub Releases](https://github.com/artem03r/jgr-recomp/releases/latest).
2. Extract the ZIP to a folder of your choice.
3. Run `jgr-recomp.exe` to open the built-in launcher.
4. Select your **Jet Grind Radio (USA, `MK-51058`)** `.cue`, `.gdi`, or `.chd` disc image and launch.

Standalone settings and VMU saves are stored in:

```text
%APPDATA%/dreamcomp/jgr/settings.ini
```

When launched through RecompLauncher, settings and saves stay inside the launcher-managed `{data}` folder.

## Controls & hotkeys

| Input | Action |
| --- | --- |
| `F1` / `Esc` / Gamepad `Select` | Open the in-game Options Menu (`General`, `Controls`, `Graphics`, `Sound`, `Achievements`) |
| `V` / Gamepad `R3` | Cycle **Camera zoom** live (`Default` -> `Far` -> `Wide` -> `Close`) |
| `Alt+M` | Toggle mouse capture in game when **Mouse aim** is enabled |
| `Alt+Enter` | Toggle borderless fullscreen |
| `F2` / `F3` | Open the in-game HUD anchor editor (`F2` outlines, `F3` list) |

In **Controls -> Edit Profile**, you can bind custom keyboard, mouse, or controller inputs, or pick the built-in **`WASD + Mouse`** preset:

- **Move (Analog Stick):** `WASD`
- **D-Pad:** `Arrow Keys`
- **Camera orbit:** Mouse (or Right Stick)
- **Jump (`A`):** `Space`
- **Dash (`B`):** `Left Shift`
- **Action / Spray (`X` / `Y`):** Left Mouse Button / Right Mouse Button
- **Triggers (`L` / `R`):** `Q` / `E`
- **Start / Pause:** `Enter`

To use original Dreamcast camera behavior instead of twin-stick/mouse orbit, switch **Twin-Stick / Mouse Camera** to **Classic** in RecompLauncher or set `twin_stick_camera = false` in `settings.ini`.

## Project status

The game is playable on Windows x64 (Vulkan 1.3) with widescreen rendering, high-res scaling, adjustable cel outlines, modern camera controls, audio, and persistent VMU saves.

- See [docs/findings/phase-06-soak-audit.md](docs/findings/phase-06-soak-audit.md) for the automated soak audit, [docs/PLAN.md](docs/PLAN.md) for milestones and roadmap (including custom graffiti PNG-to-VMU importing), [docs/GAME-INTERNALS.md](docs/GAME-INTERNALS.md) for memory/rendering/camera notes, and [docs/findings/phase-04-camera-controls.md](docs/findings/phase-04-camera-controls.md) for camera reverse-engineering notes.

When reporting an issue, please include your release version, GPU and driver version, internal resolution scale, aspect ratio, and the stage or mode where the problem occurred.

## Build from source

Requirements on **Windows 10 / 11 (x64)**:
- Vulkan 1.3-capable GPU and driver
- Visual Studio 2022 (Desktop development with C++ + Clang/LLVM `clang-cl` component)
- Ninja (`winget install Ninja-build.Ninja`)
- Khronos Vulkan SDK (`winget install KhronosGroup.VulkanSDK`)
- Python 3.12+
- Your own **Jet Grind Radio (USA, `MK-51058`)** disc image

Run from the repository root in PowerShell:

```powershell
# 1. Fetch SDL3 dependencies into dreamcomp/.deps/
python dreamcomp/tools/dc.py deps

# 2. Verify your USA disc image (MK-51058) and extract local binaries (git-ignored)
python dreamcomp/tools/dc.py setup . --disc "C:/path/to/Jet Grind Radio (USA).cue"

# 3. Configure and build jgr-recomp.exe (clang-cl + Ninja)
python dreamcomp/tools/dc.py build .

# 4. Launch the game
python dreamcomp/tools/dc.py run . --window
```

This repository enforces strict clean-room hygiene via `.gitignore` and a local pre-commit hook (`dreamcomp/tools/audit.py`) so no disc images, extracted binaries, VMU dumps, or large binary assets are ever committed.

## Credits and license

Built on [dreamcomp](https://github.com/artem03r/dreamcomp) and the Dreamcast static recompilation ecosystem. Thanks to upstream contributors and testers for bug reports and gameplay feedback. RetroAchievements support powered by RetroAchievements (`retroachievements.org`) via `elripalda/RecompAchievements` and `rcheevos`.

AI-assisted coding tools were used during development. The project uses automated soak sweeps, audio analysis, unit tests, and gameplay captures to verify behavior.

Source code is licensed under the **GNU General Public License v2.0** — see [LICENSE](LICENSE). Third-party components retain their own licenses. This is an unofficial fan project and is unaffiliated with SEGA or Smilebit.

## My other PC Recompilation projects

- **All Ports Showcase** — https://artem03r.github.io/
- **Berserk: Millennium Falcon (PS2 Recomp)** — https://github.com/artem03r/berserk-ps2-recomp
- **Spawn: In the Demon's Hand Recompiled** — https://github.com/artem03r/spawn-demon-recomp
- **Jet Grind Radio Recompiled** — https://github.com/artem03r/jgr-recomp
- **Sword of the Berserk: Guts' Rage Recompiled** — https://github.com/artem03r/berserk-recomp
- **Seaman Recompiled** — https://github.com/artem03r/seaman-recomp
- **Alien Front Online Recompiled** — https://github.com/artem03r/alien-front-recomp
- **Frame Gride Recompiled** — https://github.com/artem03r/frame-gride-recomp
- **dreamcomp (shared Dreamcast recompilation framework)** — https://github.com/artem03r/dreamcomp

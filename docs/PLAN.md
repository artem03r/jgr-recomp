# Jet Grind Radio: Recompiled — Engineering Plan

Static recompilation of **Jet Grind Radio** (Dreamcast USA Redump, `MK-51058 V1.005`, SHA-1 `dc0bda1431d97223885a22c68f7ddb3524757895`) on [`dreamcomp`](https://github.com/artem03r/dreamcomp).

## Scope & Rules
- Clean-room repository: configuration, hooks, original code, and original launcher assets only. Players supply their own disc image.
- Shared `dreamcomp/` submodule pinned to `fix/sh4-delay-slot-targets` (`13a601e`).
- Target build: Windows x64 Release (`clang-cl` + Ninja + Vulkan).

## Phases

| Phase | Goal | Status |
|---|---|---|
| **00** | Binary audit (`1ST_READ.BIN`), VBR stubs, SDK/audio/overlay scan, `docs/GAME-INTERNALS.md` | Done |
| **01** | First build + headless boot + playable Shibuya-cho Stage 1 (`0` traps, CRI ADX audio, ModVol shadows) | Done |
| **02** | Batched `[hooks]` + `IdleWait` + live cel-outline / toon / decal inspection (`1x/2x/3x` outline design) | In progress |
| **03** | Guarded Hor+ widescreen (`16:9`, `21:9` / `3440x1440`), frustum cull check, 4:3-safe HUD rules, 4:3-only screen guards | In progress |
| **04** | Modern camera (Right-Stick / Mouse orbit, `invert_y`, `vertical_camera`, `camera_zoom`), camera-relative skating, decoupled L-trigger (`Spray Paint` vs `Camera Recenter`), WASD+Mouse | Queued on `njSetCamera` caller tags |
| **05** | Jet.net offline fail-out (`0x8C2A3AE6`), VMU save layout & custom graffiti format RE (`GRF.AFS` `ARGB4444`) | RE done; fail-out wired |
| **06** | `recomplauncher.json`, `README.md`, `audit.py all`, zero-PII `package_release.py` verification | Queued |

## v0.2.0 Roadmap
- Custom graffiti PNG-to-VMU importer (`JETGRIND_SMA` `128x128`, `JETGRIND_LAR` `256x128`, `JETGRIND_XLA` `256x256`, `ARGB4444`).
- Extended per-stage / boss / rival camera mode testing across Shibuya-cho, Benten-cho, and Kogane-cho.

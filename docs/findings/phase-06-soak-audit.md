# Phase 06 -- Static Function-Table Sweep & Automated Soak Audit

## 1. Static Function-Table Sweep (`1ST_READ.BIN` vs `jgr.functions.json`)

Scanned every 4-byte aligned pointer in `0x8C010000..0x8C2FEE40` inside data/dispatch regions (`0x8C105000..0x8C21F000`, `0x8C2A4000..0x8C2FEE40`) whose target is an even address in `0x8C010000..0x8C2A4000` with a strict SH-4 prologue (`sts.l pr,@-r15`, `mov.l r8..r14,@-r15`, `fmov fr12..fr15,@-r15`) NOT present in `build/game/gen/jgr.functions.json` (`11,870` discovered functions).

**Result: `64` missing standalone SH-4 functions found** (zero `gen/jgr.cpp` recompile done yet — batched until soak sweep completes):

### 1.1 App-Code Callback (`1` function)
- `0x0C0FDA0C` (`0x8C0FDA0C`, referenced from `0x8C21BCE8`) — prologue `mov.l r14,@-r15; mov.l r13,@-r15; mov.l r12,@-r15`.

### 1.2 Kamui / Ninja Render Dispatch Tables (`63` functions)
Rare polygon/blend/fog/lighting/environment-map/specular submission variants referenced from `0x8C2A9214..0x8C2AB21C` and `0x8C2AD3F0..0x8C2AD3F4`:
- `0x0C22D664`, `0x0C22DCE0`, `0x0C22DFE0`, `0x0C22E2C0`, `0x0C22E560`, `0x0C22EDE0`, `0x0C22F060`
- `0x0C23EA4C`, `0x0C23F848`
- `0x0C242850`, `0x0C242C84`, `0x0C24310C`, `0x0C2434C8`, `0x0C243CE4`, `0x0C2441C4`, `0x0C2446F8`, `0x0C244B34`, `0x0C2450BC`, `0x0C245588`, `0x0C245AAC`, `0x0C245ED0`, `0x0C2463E8`, `0x0C24680C`, `0x0C246C84`, `0x0C247018`, `0x0C247488`, `0x0C24783C`, `0x0C247C30`, `0x0C247F38`, `0x0C2482E4`, `0x0C248784`, `0x0C248C68`, `0x0C24902C`
- `0x0C24F678`, `0x0C24FA40`
- `0x0C257E54`, `0x0C2583C8`, `0x0C2589C8`, `0x0C258E88`, `0x0C25A964`, `0x0C25F23C`, `0x0C260E78`
- `0x0C266044`, `0x0C2665F8`, `0x0C266C14`, `0x0C26710C`, `0x0C267C64`, `0x0C26869C`, `0x0C268AE8`, `0x0C269084`, `0x0C269A98`, `0x0C26A3F0`, `0x0C26A948`, `0x0C26AEF8`, `0x0C26B394`, `0x0C26B928`, `0x0C26BE34`, `0x0C26C390`, `0x0C26C7BC`, `0x0C26CCC0`, `0x0C26D170`, `0x0C26D66C`, `0x0C26DA3C`

*(Any live frame reaching one of these currently falls back to the interpreter; adding all 64 in one batched `game/jgr.toml` pass eliminates late-game render-path interpreter stutters.)*

## 2. Stage Init Table (`0x8C175B8C`, 7 Active Stages)
- `[0]` `0x8C02F5A4` (`STAGE1.AFS` — Shibuya-cho)
- `[1]` `0x8C039AF0` (`STAGE2.AFS` — Benten-cho)
- `[2]` `0x8C031AA8` (`STAGE3.AFS` — Kogane-cho)
- `[3]` `0x8C0E4E20` (late stage / `STAGE5`/`6`)
- `[4]` `0x8C0F346C`
- `[5]` `0x8C0F3AAC`
- `[6]` `0x8C0F332C`
*(Teardown table: `0x8C175BA8`, update table: `0x8C175BC4`, dispatcher: `0x8C030520`.)*

## 3. Automated Headless Soak Results (`tools/soak_sweep.py`)

### 3.1 Pre-64-Function 6-Scenario Sweep (`soak_v1`)
All 6 scenarios exited `0` with `0` traps, `0` unmapped memory accesses, `0/0` refused DMAs, and `0` new `njSetCamera` callers (`1.1x` RT across all runs). Only the 3 verified interior switch/return sites (`0x0C01BD94`, `0x0C28ED8A`, `0x0C28ED94`) appeared in untranslated call targets.

### 3.2 WAV Audio Scan (`gum_flicker`, `88.6s` 16-bit stereo 44.1 kHz PCM)
- `dropouts`: `0` (zero mid-stream all-zero runs `> 25 ms`)
- `clicks`: `0` (zero sharp discontinuities `> 16000` over `< 4000` RMS)
- `rms_db`: `-16.5 dBFS`, `peak_db`: `0.0 dBFS`, `clip_pct`: `0.013%`
- `stuck_blocks`: `2` (identical 2048-frame blocks across 88.6 s, consistent with held silence/fade)

### 3.3 Cutscene Subtitle Slide-Switch Flicker Fix (`game/hud_overrides.ini`)
- **Root cause**: In `dreamcomp/src/hud.cpp`, `hud_layout = edges` classifies each text line as `Left` / `Center` / `Right` based on whether its horizontal midpoint crosses `x = 213.3` (`1/3` of `640 px`). During Gum's typewriter cutscene slides, the opening glyphs start left of `x = 213.3` (snapping to the far-left widescreen edge) and suddenly jump to `Center` mid-sentence as the line grows.
- **Fix**: Added `game/hud_overrides.ini` (`rect=0,400,640,480 anchor=center`), loaded automatically by `dreamcomp/src/core.cpp` from next to `jgr.toml` and staged into the release zip by `tools/package_release.py`. Bottom cutscene dialogue stays centered from glyph 1 onward while Stage 1 HUD bars/timer remain edge-anchored.

### 3.4 Post-64-Function Rebuild Verification (`soak_v2`)
- **Build delta**: `697,735 -> 712,056` native SH-4 instructions (`+14,321` newly compiled across the 64 render-dispatch functions; all 15 hooks attached cleanly).
- **`stage1_orbit_0` (`16:9`, `1x` outline, `113.3 s` WAV)**: `exit=0`, `1.1x` RT, `0` traps, `0` unmapped, `0/0` refused DMAs, `58` key-ons, `0` dropouts, `0` clicks, `2` identical 46 ms fade blocks, `0.010%` clip (`-16.4 dBFS` RMS).
- **`stage1_21x9_180` (`3440:1440` true `21:9` + `180°` orbit, `3x` outline, `113.3 s` WAV)**: `exit=0`, `1.1x` RT, `0` traps, `0` unmapped, `0/0` refused DMAs, `59` key-ons, `0` dropouts, `0` clicks, `2` identical 46 ms fade blocks, `0.010%` clip (`-16.4 dBFS` RMS). Visually verified zero culled buildings, zero stretch, bold `3x` `-N` cel outlines, and clean `edges` HUD.
- **Aggregate untranslated call targets**: only the 3 verified interior switch/return sites (`0x0C01BD94`, `0x0C28ED8A`, `0x0C28ED94`); zero new `njSetCamera` callers.


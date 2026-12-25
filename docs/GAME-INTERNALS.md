# Jet Grind Radio -- Game Internals

Facts about **Jet Grind Radio** (Smilebit / SEGA, USA, `MK-51058`, V1.005), measured from the owner's disc and recorded for clean-room configuration. No copyrighted binaries, dumps or local user paths are stored here. Detail and evidence: `docs/findings/phase-00-binary.md`. Items marked *(TBD)* are not yet measured.

## Disc & Executable Identity

| Property | Value | How Measured |
|---|---|---|
| Title / Product / Version | `JET GRIND RADIO` / `MK-51058` / `V1.005` (`20001002`), area ` U` | `IP.BIN` header |
| Boot Executable | `1ST_READ.BIN` (plain / unscrambled) | `dc.py setup` |
| Size | `3,075,648` bytes (`0x2EEE40`) | file length |
| SHA-1 | `dc0bda1431d97223885a22c68f7ddb3524757895` | `sha1` of plain `1ST_READ.BIN` |
| External SH-4 overlays | **None** (monolithic) | byte-pattern scan of all 423 files |
| Other executables | `2_DP.BIN` (Dream Passport v2 browser), `SG_DPLDR.BIN`/`MAIGO.BIN` (loader) | strings; Jet.net hand-off, not an overlay |

## Memory Map & Entry Point

| Property | Address | Notes |
|---|---|---|
| Load / Link / Entry | `0x8C010000` / `0x0C010000` / `0x8C010000` | entry stub sets `CCR`, jumps to CRT0 |
| CRT0 | `0x8C21F72C` | fills `0x8C00C000..0x8C00F400` with `"SEGA"`, section init table `0x8C2A42C0` |
| App `main` | `0x8C014070` | Katana-sample loop |
| Image end / `.bss` | `0x8C2FEE40` / `0x8C2FEE40..0x8C35ABA0` | |
| Game code | `0x8C010060..~0x8C0Fxxxx` (low), SDK high (`0x8C1C....-0x8C2A....`) | |
| VBR | `0x8C000000` (engine BIOS value; game never sets it) | Katana installs 4 stubs |

### VBR stub relocations (static; runtime check pending)

| Template (link) | Size | Dest | `no_fold` |
|---|---|---|---|
| `0x0C28D240` | `0x34` | `0x8C000000` | no |
| `0x0C28D1AC` | `0x3C` | `0x8C000100` | yes |
| `0x0C28D1AC` | `0x3C` | `0x8C000400` | yes |
| `0x0C28D1E4` | `0x60` | `0x8C000600` | yes |

Extra function seeds: `0x0C28D270`, `0x0C28D400`, `0x0C28D3D8`.

## Overlay Verdict

**Monolithic.** All `*.AFS` (96), `*.ADX` (231 loose), `*.PVR`, `*.DAT`, `*.MLT`, `*.DRV` (ARM7 `SDRV`) are data. `2_DP.BIN` is a separate program for Jet.net (chain-load; needs a fail-out in the port, Phase 5).

## SDK / Middleware

Kamui `1.11.0.0`, Ninja `01100111` (Feb 2000), Shinobi `1.68`, gdFs `1.09`, CRI ADX (`ADXT 5.78`, `ADXF 5.55`, `SJ 5.53`, `mwRna/mwSb 1.33`). **No Sofdec / no `.SFD`**: cutscenes (`DEMO01..35.AFS`) are rendered in-engine.

## Disc Content Map

| Group | Files | Notes |
|---|---|---|
| Stages | `STAGE1/2/3/5/6/LAST.AFS` + `STAGE*TXP_*.AFS` | model/collision blobs + `GBIX` texture banks per area/zone |
| Player / enemies | `PLAYER.AFS` (34: `PLAY`/`PTEX`/`main`), `ENEMY.AFS` (54) | |
| Missions | `MISSIONDATA.AFS` (`JMDc` x53), `MISSIONSET.AFS` (`JMSc/JMSb`), `*_P50` variants | |
| Cutscenes | `DEMO01..35.AFS`, `EVENT.AFS`, `PLAYDEMO*.AFS` | real-time |
| UI / menus | `TITLE`, `GAME`, `GARAGE`, `SYSOPTION`, `MARKEDIT`, `GRF` (graffiti), `FONT*`, `LOAD`, `PROMO`, `SEGALOGO`, `U_*`/`E_*` variants | |
| Audio | `SND_DJTALK.AFS` (184 ADX), `SND_MUSEN.AFS` (127 ADX), 231 loose `JETRADIO/*.ADX`, `SND_SE.AFS` (`SOSB/SMSB/SMPB`), `MANATEE.DRV` | DJ Professor K radio + soundtrack |
| Browser | `DPETC/ DPFONT/ DPSS/ DPTEX/ DPWWW/`, `0GDTEX.PVR`, `YOMIKOMICHU.PVR`, `DP2.INI` | Dream Passport assets only |

## Native Frame Pacing

*Partial.* Main loop (`0x8C014070`): per iteration game tick `0x8C0143B4`, counter-driven throttle (`0x8C2858A6` / `0x8C285518` wait loop), render `0x8C014018` via `0x8C014398`. Gameplay is native 30 FPS per coordinator; exact wait divisor and per-mode behaviour (menus, QTE, cutscenes) *(TBD, runtime)*.

## Rendering Paths *(static + live TA verified)*

Detail: [`docs/findings/phase-02-rendering.md`](findings/phase-02-rendering.md).
- **Custom 2-band cel/toon renderer:** `0x8C293B3C..0x8C2957A4` (`0x8C294322` model / `0x8C294336` tree -> `0x8C294208` -> `0x8C294120` -> `0x8C2956E0` `NJD_CV_VN` kernel doing `fipr fv12,fv0` `dot(N,L) > 0` binary step, colors via `0x8C293B82(hi, sh)` e.g. `0xFF5F7597`). `toon_xform_vn` takes `r4=0x8C344E68` (`+0x14` count, `+0x18` 24B/vtx `pos+normal`).
- **Master `jtCnkDrawMotion`:** `0x8C0B8B1C` (248 callers; table `0x8C1CCF2C`, draw callbacks `0x8C1CCF00..0x8C1CCF28`).
- **Cel-outline (baked sub-mesh, TA-verified):** Gum = `List 2`, `8×8` `0x080C00AC`, `base=0xFF360000`; Beat = `List 2`, untextured `pcw=0x828C0082`, `base=0xFF220002` (`1.0–1.6 px` wider on every edge). **No single global float in `1ST_READ.BIN`.** `1x/2x/3x` hook on `0x8C294208` / `0x8C2956E0` matches `alpha==0xFF && R<=0x40 && G<=0x20 && B<=0x20` (`run_orbit_3x`: `out_h=24,276`, zero glitches).
- **Modifier-volume shadows (live-verified):** `0x8C0BA364(dir, len)` -> `0x8C2F6824`/`0x8C2F6830` (`500.0f` main, `30.0f` short); `0x8C0BA380` builds silhouette volume in `0x8CFC0008`/`0x8CFC8000` via `0x8C104198` + `0x8C103E80`, submits via `0x8C235CD2` (`175+1` ModVol headers in `ta_attract.000`, `156` in `ta_stage1`).
- **Depth / `1/W` bias helpers (`0x8CE00000`):** `0x8C0B9850/AC/08`, `0x8C0BA244/60/E0`, `0x8C02F000/064/320`.

## Widescreen Projection Addresses & Do-Not-Patch List *(live-verified `16:9` & `21:9`)*

Detail: [`docs/findings/phase-03-widescreen-hud.md`](findings/phase-03-widescreen-hud.md).
- **`_nj_screen_`:** `0x8C32E0F8` (`dist`, `w`, `h`, `cx`, `cy`); `_nj_clip_` `0x8C32E114`; `_nj_near_` `0x8C32E124`; `_nj_far_` `0x8C32E128`; **`_nj_aspect_x_` `0x8C32E12C`**; **`_nj_aspect_y_` `0x8C32E130`**.
- **`njSetAspect`:** `0x8C27A7B0` (1 app caller `0x8C101118`); **`njSetScreen`:** `0x8C27AB50` (71 callers); **`njSetCamera`:** `0x8C27A7C8` (exit `0x8C27AA3A`, 23 app callers).
- **Hor+ live-verified (`16:9` `1707x960` & `21:9` `2240x960`):** `nj_set_camera` restores `ax=1.0f` on entry and sets `ax=(4/3)/A` on exit. Zero pop-in, zero stretch, zero `NOW LOADING` clip.
- **HUD (`edges` verified):** Stage 1 points bar `x[18,300] y[35,96]` + timer `x[485.2,612] y[32,88]` (`L2`, `z=1.0`, `tcw=0x500E6DA4`) pin cleanly to outer edges with `allow_edges=true`.
- **Do-Not-Patch:** `0.75f` constants in `0x8C09EF..`, `0x8C0626..`, `0x8C062B..`, `0x8C0683..` are text scale constants (`0x8C0C11B0`), **not** aspect ratios.

## Input, Camera & State Guards *(Stage 1 live-verified)*

Detail: [`docs/findings/phase-04-camera-controls.md`](findings/phase-04-camera-controls.md).
- **Input poller `0x8C0B2828` (`pdGetPeripheral` `0x8C28951C`):** buttons `0x8C2E48CC` (stride `0x0C`: `on`/`press`/`release`), stick `0x8C2E488C` (stride `0x10`: `angle`/`mag`/`x1`/`y1`), analog `R`/`L` `0x8C2E486C` (stride `0x08`). Digital packer `0x8C027C74` (block `0x8C027C80`) tests `L=0x00010000`, `R=0x00020000`, `A=0x0004`, `B=0x0002`.
- **Global `NJS_CAMERA` (`0x8C2E9930`, 56 B):** `+0x00` `pos`, `+0x0C` `dir`, `+0x18` `roll`, `+0x1C` `ang`, `+0x20` `ncli`, `+0x24` `fcli`. All 7 live callers labeled (`0x0C020592` = main Stage 1 cam, `0x0C0B39BE` = scene fallback). **Verified `cam_yaw` sign (`run_orbit_3x`):** `+yaw` orbits camera clockwise / to the player's right.
- **L/R trigger handlers (9 total xrefs to `0x8C2E486C`):** `0x8C060310`, `0x8C060636`, `0x8C06087E`, `0x8C06613C`, `0x8C09E66C/C8`, `0x8C0E8D2A`, `0x8C0F32DA`.
- **Graffiti QTE stick-flick parser:** `0x8C04AD98` (inside entry `0x8C04AC20`; 5-state jump table `0x8C04ADF8`).
- **Idle-skip (`IdleWait`, live-verified):** `0x8C224330`, `pr=0x0C226240`, flag `0x8C32DBB0`, pass `22`. Cut host `p50` `5.89ms -> 3.73ms` (`p99` `18.35ms -> 9.73ms`), CPU `151G -> 113G`.

## Save / Graffiti Format & Jet.net *(static complete; live VMU save check in v0.2.0)*

Detail: [`docs/findings/phase-05-graffiti-vmu-jetnet.md`](findings/phase-05-graffiti-vmu-jetnet.md).
- **Jet.net chain-load:** `main` (`0x8C014134`) -> `0x8C2A3AE6` -> `0x8C2A3A80("/", "sg_dpldr.bin")` (`0x8C2A7390`/`0x8C2A7394`). Fail out cleanly here.
- **VMU 12-char dir IDs (`0x8C173AAC..0x8C173B6F`):** `JETGRIND_SYS` (`JET_SYSTEM`), `JETGRIND_SMA` (`JET_GRAFFITI_S`), `JETGRIND_LAR` (`JET_GRAFFITI_L`), `JETGRIND_XLA` (`JET_GRAFFITI_X`), `JETGRIND_NET`, `JETGRIND__VM`.
- **Graffiti format (`GRF.AFS`, 127 entries):** uncompressed **`ARGB4444`** (`2 Bpp`): Small **`128×128`** (`32,768 B`, ×34), Large **`256×128`** (`65,536 B`, ×35), XLarge **`256×256`** (`131,072 B`, ×34); plus 20 `512×512` `GBIX`+`PVRT` `VQ` textures (`67,616 B`). Confirm linear vs twiddled + VMS header/CRC on a live saved file for v0.2.0 importer.

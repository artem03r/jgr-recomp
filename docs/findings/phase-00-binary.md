# Phase 00 -- Binary & Disc Audit (Jet Grind Radio USA, MK-51058 V1.005)

Static analysis of the owner's disc. Only structural facts, addresses and hashes are recorded. Helper scripts (run from the repo root, need `pip install capstone`): `docs/findings/scripts/` (`shlib.py` = SH-4 disasm/xref helpers, `afs_inventory.py`, `overlay_scan.py`).

Status legend: **[static]** verified by reading the binary; **[runtime]** still to be confirmed with `--suggest-config` / TA dumps once a build exists.

## 1. Identity

| Item | Value |
|---|---|
| IP.BIN | `JET GRIND RADIO`, `MK-51058`, `V1.005`, `20001002`, area ` U`, SEGA ENTERPRISES |
| Boot file | `1ST_READ.BIN`, plain (unscrambled), 3,075,648 B (`0x2EEE40`) |
| SHA-1 | `dc0bda1431d97223885a22c68f7ddb3524757895` |
| Disc | 423 files / 942,524,182 B. 98% is `JETRADIO/` (ADX + AFS) |

## 2. Memory map **[static]**

| Item | Address | Evidence |
|---|---|---|
| Load / link / entry | `0x8C010000` / `0x0C010000` (alias) / `0x8C010000` | Literal pools are `0x8C`-spelled (63,696 dwords vs 310 `0x0C`, the latter data). Either spelling loads. |
| Entry stub | `0x8C010000..0x8C01002F` | 6 NOPs, sets `CCR` (`0xFF00001C`, OR `0x0800`), `jmp 0x8C21F72C` |
| CRT0 | `0x8C21F72C` | Fills `0x8C00C000..0x8C00F400` with `"SEGA"`, runs section init via table `0x8C2A42C0`, calls app `main` |
| App `main` | `0x8C014070` | Pool `0x8C21F7D8`. Katana-sample shaped (see sec. 6) |
| Image end | `0x8C2FEE40` | `0x8C010000 + 0x2EEE40` |
| `.bss` | `0x8C2FEE40..0x8C35ABA0` | Section table `0x8C2A42C0` (words 10/11) |
| App code | `0x8C010060..~0x8C2A3B28` | Game logic at low addresses (`0x8C01xxxx..0x8C0Fxxxx`), Ninja/Kamui/CRI/Shinobi at high addresses |
| SDK rodata (banners) | `0x8C2A3B28..0x8C2A73A8` | version strings, below |
| Filename table | `0x8C194280..0x8C1D5Bxx` | `*.AFS` names with language prefixes (`E_`/`U_`/`G_`/`F_`/`S_`), then `*.ADX` names (`0x8C1D5BCC..`) |

### 2.1 VBR exception stubs **[static]**, runtime check pending

No `ldc Rm,VBR` / `ldc.l @Rm+,VBR` is executed by game code (the hits in a raw byte scan are all inside data). VBR stays at the engine BIOS value `0x8C000000` (`engine/runtime/src/.../bios.cpp:145`). The Katana exception installer at `~0x8C28CFF0..0x8C28D1AC` runs four loops of `stc vbr,r14; copy words while src<=end; ocbp flush`:

| # | Template (link spelling) | Pool (start..end, inclusive) | Size | Dest |
|---|---|---|---|---|
| 1 | `0x0C28D240` | `0x8C28D240..0x8C28D270` | `0x34` | `VBR+0x000` = `0x8C000000` |
| 2 | `0x0C28D1AC` | `0x8C28D1AC..0x8C28D1E4` | `0x3C` | `VBR+0x100` = `0x8C000100` |
| 3 | `0x0C28D1AC` | same template | `0x3C` | `VBR+0x400` = `0x8C000400` |
| 4 | `0x0C28D1E4` | `0x8C28D1E4..0x8C28D240` | `0x60` | `VBR+0x600` = `0x8C000600` |

* Berserk's identical layout shows trimmed sizes `0x34/0x34/0x34/0x58`; here the full inclusive Katana loop length is used. The last dword of #2/#3/#4 is the first dword of the next template (harmless padding).
* Templates 2-4 save `r0` into **their own literal slot** (`mova pool,r0; mov.l r1,@r0` ... later `mov.l pool,r0`). A constant-folding translator would restore `r0 = 0`, so these three need `no_fold = true`.
* Jump targets reachable only from the copies (seed as `[functions] extra`): `0x8C28D270` (common exception handler), `0x8C28D400` (common interrupt handler), `0x8C28D3D8`.
* Stub #1 does `jsr @0xAC004000` (uncached view of `0x0C004000`): expect `--suggest-config` to report whatever Katana installs there at runtime. **[runtime]**

## 3. Overlay verdict **[static]**

**No SH-4 overlays for the game.** A byte-pattern scan (`rts;nop`, `sts.l pr,@-r15`, `lds.l @r15+,pr`) over all non-audio files finds real code only in:

| File | Size | Verdict |
|---|---|---|
| `1ST_READ.BIN` | 3,075,648 | the game |
| `2_DP.BIN` | 2,808,036 | **Dream Passport v2** (ACCESS NetFront/"Avefront2.0", JVLite Java VM, libjpeg). Same `0x8C010000` entry stub as the game. Used for Jet.net. |
| `SG_DPLDR.BIN`, `MAIGO.BIN` | 14,856 each | SEGA `MAIGO Ver.1.103` loader (loader for the browser) |

The game names `/sg_dpldr.bin` at `0x8C2A738F` (Shinobi boot-load API). Hand-off replaces the whole process (not an overlay): **do not add relocations for it**; Jet.net must fail out gracefully (Phase 5). Everything else (`STAGE*`, `DEMO*`, `PLAYER`, `ENEMY`, `EVENT`, `GRF`, ...) is data.

## 4. Disc content inventory **[static]**

* **No Sofdec / SFD:** zero `.SFD` files; no `mwPly`/`mwSfd`/MPEG strings in the binary. The `.INI` mentions `end.sfd` only in a commented-out line (Dream Passport). Cutscenes are real-time in-engine (`DEMO01..35.AFS`, 2 entries each: a pointer-fixup model/anim blob whose first dword is an `0x8Cxxxxxx` self pointer + one `GBIX` PVR bank).
* **Audio:** CRI ADX (`ADXT 5.78`, `ADXF 5.55`, `SJ 5.53`, `mwRna/mwSb 1.33`, `sd for DC 2.02.02`) + AICA banks. `JETRADIO/` has 231 `.ADX` (DJ Professor K radio / soundtrack: `CLR_*`, `BOUT_*`, `DRA_*`, `IMP_*`, `JUS_*`, `LET_*`, ... plus 8 large loose files `F_RADIO`, `HUM_M2`, `TN_GRACE`, ...), `SND_DJTALK.AFS` (184 ADX), `SND_MUSEN.AFS` (127 ADX), `E_SND_MUSEN.AFS` (37 ADX), `DPETC/VOICE.AFS` (383 ADX, browser), `SND_SE.AFS`/`E_SND_SE.AFS` (80 each: `SOSB` x61, `SMSB` x6, `SMPB` x6), `MANATEE.DRV` (ARM7 `SDRV`), `DP2SOUND.MLT` (`SMLT`).
* **AFS:** 96 archives, no name tables. Entry magics: `GBIX` (PVR textures), `JMSc/JMSb` (mission set), `JMDc` (mission data), `PLAY`/`PTEX`/`main` (`PLAYER.AFS`, 34 entries), `SOSB/SMSB/SMPB`, ADX (`0x80 00 xx xx`), LZ-like blobs starting `11 25 02 00` / `13 25 04 00` / `17 25 06 00` (ENEMY, FONT3D*, STAGE1/2/5/6/LAST: probably compressed Ninja model + texlist, type TBD), pointer-fixup blobs (first dword `0x8Cxxxxxx`) in `DEMO*`, `EVENT`, `GAME`, `TITLE`, `GARAGE`, `MARKEDIT`, `SYSOPTION`, `PLAYDEMO`, `TESTPLAY`, `STAGECHK`.
* **Language prefixes:** `U_*` variants exist for `GAME`, `GARAGE`, `GRF`, `SEGALOGO`, `SYSOPTION`, `TITLE` (USA); `E_*` for `FONT*`, `GAME`, `MARKEDIT`, `MISSIONDATA`, `MISSIONSET`, `SND_*`, `TUTORIAL` (English/shared) -- which prefix each screen picks is a Phase 3/5 question.
* `DP2.INI` is browser config (paths into `/dpetc`, `/dpfont`, `/dpss`, `/dpwww`), not game config.

## 5. SDK stack **[static]**

| Library | Banner (address) |
|---|---|
| Kamui | `KAMUI Ver 1.11.0.0 Build:Jul 26 1999` (`0x8C2A44E0`), `KMUTIL 1.0.0.0` |
| Ninja | `Ninja Ver 01100111 Build:Feb 23 2000` (`0x8C2A4D7C`) |
| Shinobi | `Version 1.68` (`0x8C2A50A1`), `syStartCw 1.17`, `gdFs 1.09`, `kd 1.48`, `pd 1.50`, `pdVib 2.01`, `syCache 2.01`, `syBt 1.06`, `bu 1.47` |
| CRI | `ADXT 5.78`, `ADXF 5.55`, `SJ 5.53`, `LSC 1.02`, `mwRna 1.33`, `mwSb 1.33`, `sd 2.02.02` |

Kamui code cluster: PVR register pool refs at `0x8C222E44..0x8C223ADx` (`STARTRENDER` pool `0x8C22338C`, `SOFTRESET` `0x8C21F924/0x8C222FE8`, `TA_OL_BASE`/`TA_ISP_BASE` `0x8C222FF0/FF8`, `TA_GLOB_TILE_CLIP` `0x8C223784`, `ISTNRM` `0x8C223444/0x8C223ABC`, `SPG_STATUS` `0x8C223458`). Second SPG_STATUS/VBLANK users: `0x8C27BC80`, `0x8C286004/0x8C286134/0x8C286138` (Shinobi/Ninja video).

## 6. Game loop structure **[static, partial]**

`main` (`0x8C014070`) is Katana-sample shaped: init `0x8C01419C` (SDK + game init), `0x8C014338` (game init 2), then a loop that, per iteration, calls `0x8C0CB0E4` (exit/soft-reset check), game tick `0x8C0143B4` (6 subsystem calls: `0x8C2982F2`, `0x8C0B33CC`, `0x8C27147A`, `0x8C27EE64`, `0x8C0B127C`, `0x8C0B263C`), `0x8C285918`, `r13=0x8C2858A6()`, then spins `while (0x8C285518(r13) != 1)` and `0x8C285900()` -- a counter-driven frame throttle/vsync wait, and the render call `0x8C014018` (6 sub-calls) via wrapper `0x8C014398`.

**[runtime]** The wait divisor / real 30 vs 60 FPS cadence per mode (gameplay, menus, QTE/graffiti, cutscenes) has not been measured yet. Coordinator note: gameplay is native 30 FPS. Use `dreamcomp/tools/pacing.py` + `--profile` once a build runs; do not hardcode from this note.

## 7. Runtime `--suggest-config` Verification (Phase 1, 300-frame headless boot)

First headless boot passed (exit 0, 89 renders, 90 swaps, 0 traps, 0 unmapped accesses; all 4 VBR relocs decoded 100% with 0 not lowered). All 3 `--suggest-config` candidates were **verified and rejected**:

| Candidate | Verdict | Evidence |
|---|---|---|
| `[[relocations]] source=0x0C2AE100 size=0x80 dest=0x8C00E0B8` | **REJECT (DATA)** | `0x8C2AE100` is `_nj_unit_matrix_` (4×4 identity float matrix) + `0x40` zero bytes; **not** SH-4 code. |
| `[functions] extra: 0x0C28ED8A` | **REJECT (interior block)** | Switch-case target after jump table at `0x8C28ED68..0x8C28ED7C` (`jsr @0x8C28FC58` + `bra 0x8C28EEF6`); relies on caller `r14`, not a standalone entry. |
| `[functions] extra: 0x0C28ED94` | **REJECT (return site)** | Literally `bra 0x8C28EEF6` immediately after `jsr @0x8C28FC58` (`0x8C28ED90`); hit 1× only when returning through the interpreter. |

### `run_02` Verification (3600-frame attract/title run, Shibuya-cho)

| Candidate | Verdict | Evidence |
|---|---|---|
| `[functions] extra: 0x0C02F5A4` | **ACCEPT (real fn)** | Full `r8..r14,pr` prologue (`add #-24,r15`); slot `[0]` of stage/mission init table `0x8C175B8C` (`jsr @r0` at `0x8C03054C`). |
| `[functions] extra: 0x0C039AF0, 0x0C031AA8, 0x0C0E4E20` | **ACCEPT (proactive)** | Slots `[1..3]` of the **same** table `0x8C175B8C`; all 3 have full prologues and were missing from `jgr.functions.json`. |
| `[functions] extra: 0x0C02F796, 0x0C02F7BA` | **REJECT (interior sites)** | Return sites inside `0x0C02F5A4` (e.g. `0x8C02F7BA` is right after `jsr @0x8C03144C`). |
| `[functions] extra: 0x0C01BD94` (`run_06`) | **REJECT (interior site)** | Return site immediately after `jsr @0x8C05CDF8` (`0x8C01BD90`) inside `0x8C01BD80`. |
| `[[relocations]] 0x0C2AE0EC/100/134/138/13C -> 0x8C00D8A8..F318` | **REJECT (DATA)** | Slices of float identity matrices / zeroes around `_nj_unit_matrix_` (`0x8C2AE100`). |

(Re-audit if any future gameplay `--suggest-config` trace surfaces hot indirect targets.)

## 8. Completed Static RE Index

* [`phase-02-rendering.md`](phase-02-rendering.md) -- 2-band cel/toon renderer, `jtCnk`, modvol shadows, depth/`1/W` bias, negative static result for global outline scalar.
* [`phase-03-widescreen-hud.md`](phase-03-widescreen-hud.md) -- `_nj_screen_` / `njSetAspect` / `njSetCamera` Hor+ trap, frustum cull `0x8C234624`, text-scale do-not-patch list.
* [`phase-04-camera-controls.md`](phase-04-camera-controls.md) -- input struct, all 9 L/R xrefs, 23 `njSetCamera` call sites, QTE stick-flick state machine.
* [`phase-05-graffiti-vmu-jetnet.md`](phase-05-graffiti-vmu-jetnet.md) -- Jet.net loader `0x8C2A3AE6`/`0x8C2A3A80`, VMU IDs, `GRF.AFS`/`MARKEDIT.AFS`.

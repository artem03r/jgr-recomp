# Phase 04 -- Cameras, Input Layout, L-Trigger & Graffiti QTE (Static RE)

Measured statically from USA `1ST_READ.BIN` (`MK-51058 V1.005`, SHA-1 `dc0bda1431d97223885a22c68f7ddb3524757895`). **[runtime]** = map exact caller to gameplay mode (Garage, skating, grinding, wall-ride, QTE, police/SWAT/heli/boss, rivals, cutscenes) via live breakpoint/log once booted.

## 1. Input Struct Layout (`0x8C0B2828` -> `pdGetPeripheral` `0x8C28951C`) **[static]**

Polled once per frame for controllers `0..3` in `0x8C0B2828` (called from `0x8C014338`):

| Global Base | Stride | Fields |
|---|---|---|
| `0x8C2E48CC` | `0x0C` (12 B) | `+0x00` `on` (`pd+8`), `+0x04` `press` (`pd+16`), `+0x08` `release` (`pd+20`) |
| `0x8C2E488C` | `0x10` (16 B) | `+0x00` `stick_angle` (`Angle`, `atan2(x1, -y1)` via `0x8C103DF0` — angle `0` = UP/forward), `+0x04` `stick_mag` (`float`, `[0, 1]`, `hypot(x1,y1)/max`), `+0x08` `x1` (`s32`), `+0x0C` `y1` (`s32`, Shinobi convention: **`y1 < 0` is UP**, negated via `neg r3,r3` at `0x8C0B2882`!) |
| `0x8C2E486C` | `0x08` (8 B) | `+0x00` `r` (`u32`, analog `pd+24`), `+0x04` `l` (`u32`, analog `pd+26`) |

Player button packer **`0x8C027C74`** (instruction block `0x8C027C80..0x8C027D20`; verified entry `0x8C027C74` in `jgr.functions.json`) reads `0x8C2E48CC[*(r4+0x88)].on` and packs into `*(u8*)(r4+0x6D)`:
- bit `0` (`0x01`): `A` (`0x00000004`)
- bit `1` (`0x02`): `B` (`0x00000002`)
- bit `2` (`0x04`): `R` digital (`0x00020000`, `PDD_DGT_TR`)
- bit `3` (`0x08`): `L` digital (`0x00010000`, `PDD_DGT_TL`)

## 2. L/R Trigger Handlers (Complete Static Inventory) **[static]**

Only **9** code sites in the entire binary reference the analog L/R trigger array `0x8C2E486C`:

| Site | Behavior | Notes |
|---|---|---|
| `0x8C0B28D0` | Input poller | Writes `pd->r` (`+0`) and `pd->l` (`+4`). |
| `0x8C060320` (fn `0x8C060310`) | `(L - R) / 255.0f` + stick | Guarded by `*(obj + 0x278)`; table/vtable dispatched (no direct BSR caller). Likely camera/replay/orbit pan mode. |
| `0x8C060646` (fn `0x8C060636`) | Analog L/R + stick angle (`0x8C27AF2C`) | Same family (`*(obj + 0x278)`). |
| `0x8C06088E` (fn `0x8C06087E`) | Analog L/R + stick (`sin/cos` `0x8C2712D0`) | Same family (`*(obj + 0x278)`). |
| `0x8C06614C` (fn `0x8C06613C`) | Reads `L/R` + `stick` indexed by `0x8C1B4AB8[*(obj+0xC4)]` | Mode-indexed handler (graffiti/camera/player state candidate). |
| `0x8C09E66C` / `0x8C09E6C8` | L/R paging (`0x8C2FAD78 ± 16`, threshold `> 0x80`) | Edge-gated by `0x8C2C5C98` (menu/radio/selector). |
| `0x8C0E8D2A` / `0x8C0F32DA` | `any_input_pressed()` | Checks stick + `R` + `L` non-zero (attract/idle/skip). |

Digital `L` (`0x00010000`) / `R` (`0x00020000`) appear in player input packer `0x8C027C74` (`0x8C027CCC`/`0x8C027CF6` -> `player+0x6D` bit `3` / bit `2`) and also in `0x8C02567C` / `0x8C0256C8` (direct `0x8C2E48CC & 0x10000` check incrementing a float gated by `*(obj+120)`).
- **[runtime]** Separate L-trigger **camera recenter** vs **spray paint** cleanly once we capture a live Stage 1 frame standing next to a sprayable graffiti spot (`run_06` did not hit a spray spot yet).

### Active Graffiti QTE Task Guard (Verified Replacement for `0x8C2C3860`)
- The earlier `0x8C2C3860` candidate (`0x8C04AC20` -> `0x8C04AE1E`) is **NOT** the Stage 1 gameplay graffiti QTE flag — it stores a non-gameplay task pointer and is never cleared back to `0`.
- Verified active task pointer table: **`0x8C2E7114`** (registered by `0x8C0B373C`, cleared back to `0` on unlink by `0x8C0B382E`).
- Large/XL/tutorial directional graffiti QTE stick-flick tasks live at:
  - **Task ID `30`** (`0x8C2E718C`): spawned by `0x8C03345C` with update handlers `0x8C033844`, `0x8C034EA8`, `0x8C03527C`.
  - **Task ID `89`** (`0x8C2E7278`): spawned by `0x8C032968` with update handler `0x8C032AA8`.
- `src/jgr.cpp` checks `is_graffiti_qte_active(m)` (`table[30] != 0 || table[89] != 0`) to auto-yield both free-orbit camera override and camera-relative stick rotation during every graffiti QTE.

## 3. Global Camera Struct & All 23 `njSetCamera` Call Sites **[static]**

### Global `NJS_CAMERA` (`0x8C2E9930`, 56 B copied by `0x8C020580`)
| Offset | Type | Field |
|---|---|---|
| `+0x00..+0x0B` | `float[3]` | `px, py, pz` (eye position) |
| `+0x0C..+0x17` | `float[3]` | `vx, vy, vz` (view direction vector passed to `njSetCamera` `0x8C27A7C8`) |
| `+0x18` (`24`) | `Angle` (`s32`) | `roll` |
| `+0x1C` (`28`) | `Angle` (`s32`) | `ang` (horizontal FOV angle, Ninja units `65536 = 2*pi`) |
| `+0x20` (`32`) | `float` | `ncli` (near clip, negated into `_nj_near_`) |
| `+0x24` (`36`) | `float` | `fcli` (far clip, negated into `_nj_far_`) |

`0x8C27A7C8` (`njSetCamera`, exit `0x8C27AA3A`) is Ninja's standard vector camera (`px,py,pz`, `vx,vy,vz`, `roll`, `ang`, `ncli`, `fcli`):
- Horizontal basis vector uses `sqrt(vx^2 + vz^2)` (`0x8C27A7F4..0x8C27A836`). **Live-verified `cam_yaw` sign (`run_orbit_3x`, `JGR_TEST_YAW_DEG=45`, `orbit=2332`):** **`+yaw` rotates the camera clockwise / to the player's right** (viewing front-left toward the convenience store), with zero fighting or culling.
- **Core apply wrapper:** `0x8C020580` calls `njSetCamera(r4)`, copies 56 bytes into global `0x8C2E9930`, then calls `0x8C1034F0`.
- **Scene render apply:** `0x8C0B39A4` passes `0x8C2E9930` to `njSetCamera` at `0x8C0B39B2`.

### All 23 App Callers of `njSetCamera` (`0x8C27A7C8`)
Every camera mode (Garage, skating, grinding, wall-ride, graffiti QTE, police/SWAT/heli/boss chase & intro pans, rivals, menus, cutscenes) goes through these **23** call sites (`+ 4` Kamui callers `0x8C22FC46/FDCE/FFFE/230186`):

`0x8C017352`, `0x8C017EA2`, `0x8C02058C` *(copies to `0x8C2E9930`)*, `0x8C0229CA`, `0x8C024E72`, `0x8C025B50`, `0x8C0262D8`, `0x8C0416A4`, `0x8C04BE38`, `0x8C04E674`, `0x8C063F54`, `0x8C064330`, `0x8C0646C6`, `0x8C0649C0`, `0x8C065C00`, `0x8C09DCBC`, `0x8C0B39B2` *(global `0x8C2E9930`)*, `0x8C0C52CC` *(`0x8C1CDD10+84`)*, `0x8C0CFC98`, `0x8C0E0FBC`, `0x8C0E9086`, `0x8C0ED754`, `0x8C0F65AA`.

### Live-Observed `njSetCamera` Callers (`JGR_LOG_CAMS=1`, `run_16x9`, Title -> Intro -> Stage 1)

| `pr` (return addr) | Enclosing Fn | Role |
|---|---|---|
| `0x0C020592` | `0x8C020580` (`cam_apply_global`) | **Primary Stage 1 gameplay / cutscene camera** (copies 56B `NJS_CAMERA` -> `0x8C2E9930`). |
| `0x0C0B39BE` | `0x8C0B39A4` (`scene_cam_apply`) | Default scene render camera (applies global `0x8C2E9930` when task has no `+0x14` render callback). |
| `0x0C0CFC9E` | `0x8C0CFC8C` | Title / cutscene / intro camera (applies `r4+0x80` -> `0x8C2E9930`). |
| `0x0C024E7A` | `0x8C024E58` | Task/object camera (`r4+0x70`). |
| `0x0C017358` | `0x8C01733C` | Fixed-FOV stack camera (`ang=0x3C71`, ~85 deg). |
| `0x0C017EAA` | `0x8C017E08` | Stack camera (normalized vector). |
| `0x0C09DCB8` | `0x8C09DC4C` | Timed demo/cutscene camera (`fr15` duration gate). |

*(Free-orbit note: **do NOT** override `0x0C0CFC9E`, `0x0C09DCB8`, `0x0C017358`, `0x0C017EAA`, or `0x0C024E7A`; gate free-orbit on active Stage 1 gameplay via `0x0C020592` / `0x0C0B39BE` plus active task ID `0x8C2E9C78`/`7C` so menus, title, cutscenes, and demos never fight the mouse/right-stick.)*

**[runtime]** Tag remaining 16 sites once we reach Garage, grinding, wall-ride, graffiti QTE, police/SWAT/heli/boss chase, and rivals. Also note: `0x8C2E9930` is overwritten by `0x8C020580`, making `njSetCamera@entry` the universal single-point hook once we have the exact mode guard flags.

## 4. Graffiti QTE Stick-Flick Parser **[static]**

**`0x8C04AD98`** (inside verified function entry **`0x8C04AC20`**; state-machine table at `0x8C04ADF8`):
- Shifts previous raw analog stick `(x, y)` from `obj+0x98/+0x9C` to `obj+0xA0/+0xA4`.
- Loads current `(x1, y1)` from `0x8C2E488C+0x08/+0x0C` into `obj+0x98/+0x9C`.
- Dispatches on `*(s32*)(obj + 0x6C)` (`0..4`) via jump table `0x8C04ADF8`:
  - `[0]` `0x8C04AE0C`
  - `[1]` `0x8C04AE50`
  - `[2]` `0x8C04AE80`
  - `[3]` `0x8C04AEC4`
  - `[4]` `0x8C04AEE4`

## 5. Verified Idle-Skip (`IdleWait`) & Proposed Batched `[hooks]` Draft **[static, `jgr.functions.json`-verified]**

### `IdleWait` (matches `dreamcomp/docs/HOOKS.md` byte-for-byte on USA `MK-51058 V1.005`)
- Callback: **`0x8C224330`** (`rts; nop`, verified in `jgr.functions.json`)
- Loop call `pr`: **`0x0C226240`** (call at `0x8C22623C`, delay slot `0x8C22623E`)
- Flag: **`0x8C32DBB0`** (loaded `0x8C22622E`, tested `0x8C226232`)
- Pass length: `22` cycles

### Verified Function Entries for Batched `[hooks]` (wait for Stage 1 `--suggest-config` + TA dump before committing to `game/jgr.toml`)
```toml
[hooks]
"0x8C224330" = "vsync_idle_cb@entry"     # IdleWait: pr=0x0C226240, flag=0x8C32DBB0, pass=22
"0x8C27A7C8" = "nj_set_camera"           # Hor+ ax restore/apply + mode/orbit hook (all 23 app callers)
"0x8C27A7B0" = "nj_set_aspect@entry"     # Override ax=(4/3)/A when active
"0x8C27AB50" = "nj_set_screen"           # Optional HUD/viewport tracking (71 callers)
"0x8C0B2828" = "input_poll@exit"         # Analog/digital input + free-orbit right-stick / L-recenter
"0x8C027C74" = "pack_player_btns"        # Player button packer (A/B/R/L -> obj+0x6D)
"0x8C0B2F18" = "scene_render@entry"      # Frame counter / mode state guard (0x8C2E9C78/7C)
"0x8C020580" = "cam_apply_global@entry"  # Copies 56B NJS_CAMERA to 0x8C2E9930
"0x8C0B39A4" = "scene_cam_apply@entry"   # Applies global 0x8C2E9930
"0x8C0C5254" = "overlay_cam_render"      # Overlay/secondary view (0x8C1CDD10)
"0x8C0BA364" = "modvol_shadow_set@entry" # Shadow modifier-volume dir/length
"0x8C293B3C" = "toon_set_light@entry"    # Cel/toon light + screen cache (dist*ax, dist*ay)
"0x8C2A3AE6" = "jetnet_launch@entry"     # Fail-out instead of chain-loading /sg_dpldr.bin
```
All 23 enclosing functions of `njSetCamera` (`0x8C27A7C8`) callers (verified in `jgr.functions.json`):
`0x8C01733C`, `0x8C017E08`, `0x8C020580`, `0x8C0229C0`, `0x8C024E58`, `0x8C025924`, `0x8C026234`, `0x8C04165C`, `0x8C04BDFC`, `0x8C04E608`, `0x8C063EC8`, `0x8C0642A4`, `0x8C06467C`, `0x8C064964`, `0x8C065B48`, `0x8C09DC4C`, `0x8C0B39A4`, `0x8C0C5254`, `0x8C0CFC8C`, `0x8C0E0F50`, `0x8C0E8F5C`, `0x8C0ED6F8`, `0x8C0F63F0`.

Additional magnitude-threshold stick reader: **`0x8C0515B0`** (compares `stick_mag` against `*(0x8C2C51F4) + const`, toggles `obj+0x7C`, plays SFX via `0x8C0E6354`).
**[runtime]** Verify `0x8C04AD98` is indeed the active graffiti QTE flick detector (vs menu cursor), and verify `0x8C05FAD2` (`0x8C05FAC8`, state `< 12`, accumulates `stick_mag * sin/cos` into `obj+0x300/+0x304` — camera orbit / steering candidate!).

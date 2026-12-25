# Phase 03 -- Widescreen Projection, Frustum Culling, PVS & HUD (Static RE)

Measured statically from USA `1ST_READ.BIN` (`MK-51058 V1.005`, SHA-1 `dc0bda1431d97223885a22c68f7ddb3524757895`). **[runtime]** items require live `16:9` / `21:9` (`3440x1440`) screenshot captures.

## 1. Ninja Screen, Aspect & Projection Globals **[static]**

| Symbol | Address | Type / Default | Evidence |
|---|---|---|---|
| `_nj_screen_.dist` | `0x8C32E0F8` | `float` (`500.0` init, `450.0` app) | `0x8C27C3DE`, `0x8C27AB50`, `0x8C27A9EA` |
| `_nj_screen_.w` | `0x8C32E0FC` | `float` (`640.0` or `320.0`) | `0x8C27BD6C`, `0x8C27A9C8` |
| `_nj_screen_.h` | `0x8C32E100` | `float` (`480.0` or `240.0`) | `0x8C27BD8E`, `0x8C27CB5C` |
| `_nj_screen_.cx` | `0x8C32E104` | `float` (`w/2`) | `0x8C27C3F0` |
| `_nj_screen_.cy` | `0x8C32E108` | `float` (`h/2`) | `0x8C27C3FE` |
| `_nj_current_matrix_ptr_` | `0x8C32E10C` | `NJS_MATRIX*` | `0x8C1032E4` (`jtPushMatrix`) |
| `_nj_clip_` | `0x8C32E114` | `float[4]` (`left,top,right,bottom`) | `0x8C27C42C`, `0x8C27D39E`, `0x8C234650` |
| `_nj_near_` | `0x8C32E124` | `float` (`1.0` init) | `0x8C27C3F4`, `0x8C27A9E8` |
| `_nj_far_` | `0x8C32E128` | `float` (`60000.0` init) | `0x8C27C41E`, `0x8C27A9EC` |
| `_nj_aspect_x_` | `0x8C32E12C` | `float` (`1.0` init) | `0x8C27A7B0` (`njSetAspect`) |
| `_nj_aspect_y_` | `0x8C32E130` | `float` (`1.0` init) | `0x8C27A7B4` (`njSetAspect`) |
| `_nj_control_3d_flag_` | `0x8C32E140` | `u32` | `0x8C27125C` (`njControl3D`) |
| App default view struct | `0x8C21C090` | `+0x24`: `dist=450`, `w=640`, `h=480`, `cx=320`, `cy=240`, `ax=1.0`, `ay=1.0` | `0x8C101106..0x8C10111C` |

### Key Projection Functions

| Function | Address | Behavior |
|---|---|---|
| `njSetAspect(ax, ay)` | `0x8C27A7B0` | Writes `fr4 -> 0x8C32E12C`, `fr5 -> 0x8C32E130`. Only **1** direct caller in app code (`0x8C101118`, reading `0x8C21C0C8/CC`). |
| `njSetScreen(s)` | `0x8C27AB50` | Copies `s->dist, s->cx, s->cy` to `_nj_screen_`. **71** app callers (3D views + custom HUD/overlay passes). |
| `njSetCamera(cam)` | `0x8C27A7C8` (exit `0x8C27AA3A`) | Sets view matrix, writes `_nj_near_` = `-cam->ncli`, `_nj_far_` = `-cam->fcli`, and computes **`_nj_screen_.dist = (w / _nj_aspect_x_) / (2 * tan(ang / 2))`** (`0x8C27A9C8..0x8C27A9F2`). **23** app callers + 4 Kamui callers. |
| `njSetCameraAngle(cam, ang)` | `0x8C27AA74` | Writes `cam+0x1C`. |
| `njSetCameraClip(cam, near, far)` | `0x8C27AA7C` | Writes `cam+0x20`, `cam+0x24` (clamped). |
| `njCalcScreen` | `0x8C278C20` | Projects 3D point using `dist * ax`, `dist * ay`, `cx`, `cy`. |

## 2. Hor+ Widescreen Math (Avoid Vert- Trap!) **[static]**

> [!WARNING]
> Because `njSetCamera` (`0x8C27A9D4`) computes `dist = (w / _nj_aspect_x_) / (2 * tan(ang / 2))`, simply setting `_nj_aspect_x_ = 0.75` (for `16:9`) **before** `njSetCamera` makes `dist` `4/3x` larger, turning widescreen into **Vert-**!

Correct **Hor+** strategy for `PortInfo::widescreen` (for target aspect `A`, e.g. `16/9` or `3440/1440 = 2.3889`):
- Let `s = (4.0f / 3.0f) / A` (`0.75` for `16:9`, `0.5581` for `3440x1440`).
- Set `_nj_aspect_x_` (`0x8C32E12C`) = `s` (leaving `_nj_aspect_y_` = `1.0f`).
- In **`njSetCamera@exit`** (`0x8C27AA3A`), multiply `_nj_screen_.dist` (`0x8C32E0F8`) by `s` so `dist * ax` scales down horizontally by `s` while `dist` itself stays at the 4:3 value -- Wait: verify the algebra!
  - At 4:3 (`s=1`): `sx = cx + (x/z) * dist_43`, `sy = cy + (y/z) * dist_43`.
  - Desired Hor+: **vertical** scale stays `dist_43`, **horizontal** scale becomes `s * dist_43`!
  - Therefore set: `_nj_screen_.dist = dist_43` (**computed with `ax = 1.0f`** — i.e., hook `njSetCamera@entry` to temporarily restore `ax = 1.0f`, then at `njSetCamera@exit` set `ax = s` and `ay = 1.0f`!).
  - Wait: double-check `0x8C2956E0` (JGR's toon shader!) and `0x8C234624` (frustum cull!): both compute `sx_scale = dist * ax`, `sy_scale = dist * ay`. With `dist = dist_43`, `ax = s`, `ay = 1.0`:
    - `sx_scale = dist_43 * s` (Hor+ widened!).
    - `sy_scale = dist_43 * 1.0` (exact 4:3 vertical FOV preserved!).
    - **And** `0x8C293B3C` caches `(dist * ax, dist * ay, cx, cy)` into `0x8C344E68+0x24..0x30`, so calling `0x8C293B3C` *after* setting `ax = s` automatically picks up Hor+ for cel-shaded characters too!

## 3. Frustum Culling & PVS / Visibility Audit **[static; runtime verify]**

### 3.1 Ninja Bounding-Sphere Frustum Cull (`0x8C234624`) **[static]**
Called by `0x8C234EC6`, `0x8C235950`, `0x8C235ACA`, and JGR's toon renderer **`0x8C294226`** (when `_nj_control_3d_flag_ & 0x100`):
- Z test: `fv4.z + r` against `_nj_far_` (`0x8C32E128`) and `_nj_near_` (`0x8C32E124`).
- Horizontal X test: `cx + (fv4.x ± r) * (dist * ax / z)` against `_nj_clip_.left` (`0x8C32E114`) and `_nj_clip_.right` (`0x8C32E11C`).
- **Automatically widens with Hor+ widescreen** as long as `ax = s` and `_nj_clip_` matches the viewport (verify `_nj_clip_` left/right at runtime in `0x8C27D39E` -- if it stays `[0, 639]`, `ax = s` handles it cleanly without patching!).

### 3.2 App-Side Stage Culling / PVS **[live-verified `16:9` & `21:9`]**
- `0x8C09D208` / `0x8C09D218` call `0x8C273454` (Ninja clip/bounds check).
- **Verified live (`run_16x9` `1707x960` and `run_21x9` `2240x960`):** zero building pop-in, zero peripheral culling, and zero stretch across full `16:9` and `21:9` Hor+ viewports in Shibuya-cho (`STAGE1`). `NOW LOADING` robot screen renders cleanly with zero clipping at both `16:9` and `21:9`. Re-verify `STAGE2` (Benten) / `STAGE3` (Kogane) during extended playthrough.

## 4. 2D / HUD / Menu Screen Map & Do-Not-Patch List **[static, partial]**

| Item | Address / Asset | Notes |
|---|---|---|
| Text width / formatter | `0x8C0C11B0` | Parses `$c` (color, 5B) and `$n` (newline, 2B). **Do NOT patch `0.75f` constants in `0x8C09EF..`, `0x8C0626..`, `0x8C062B..`, `0x8C0683..` -- those are text scale factors, NOT aspect ratios!** |
| Main overlay / camera render | `0x8C0C5254` (guard `0x8C0C5384`) | Reads `0x8C1CDD10` (`+12/+16` screen dims, `+84` `NJS_CAMERA`), calls `njSetScreen` (`0x8C0C52B4`) and `njSetCamera` (`0x8C0C52CC`). |
| Game scene/task table | `0x8C2E99A8` (max 90 slots), active `0x8C2E9C78`/`0x8C2E9C7C`, render vtable `+0x14` | Dispatched in `0x8C0B2F18`; lookup helper `0x8C0B3858(id)` (e.g. `id=106` at `0x8C049766`, `id=6` at `0x8C032AB6`). |
| `"Now Loading"` string | `0x8C1CE883` + `LOAD.AFS` | Exact screen-slide clip coordinates need **[runtime]** capture / `LOAD.AFS` inspection. |
| 2D / `njSetScreen` dense pages | `0x8C037000`, `0x8C049000`, `0x8C101000`, `0x8C033000`, `0x8C034000`, `0x8C0F7000`, `0x8C023000`, `0x8C024000`, `0x8C028000`, `0x8C02B000` | Pages containing `640/480/320/240` float sets for HUD/radar/spray/timer/QTE/Garage/map. |
| 4:3-only screens to guard **[runtime]** | `GARAGE.AFS` SYSTEM menu, load/save (`"     SAVE?      "` at `0x8C21A855`), stage map, `"NOW LOADING"` clip | Identify exact active task IDs (`0x8C2E9C78`) at runtime so `hud_promote` / 4:3 pillarbox guards can key cleanly on them. |
| HUD anchors (Stage 1 `ta_stage1` + live `edges` verified!) | `L2`, `z=1.0`, `256×256`, `tcw=0x500E6DA4`, `tsp=0x9491A4ED`, `base=0xFFFFFFFF` | **Top-left points bar + label:** `x[18.0, 300.0] y[35.0, 96.0]`; **Top-right timer (`95.20`):** `x[485.2, 612.0] y[32.0, 88.0]`. Live verified with `hud_layout=edges` (`run_orbit_3x`): cleanly pinned to outer `16:9` corners (`66,994` primitives corrected). `run_21x9` bottom tutorial text (`] joystick forward.`) is scrolling marquee text, not a widescreen clip. |

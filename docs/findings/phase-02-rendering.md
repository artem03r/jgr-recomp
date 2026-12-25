# Phase 02 -- Rendering, Cel-Shading, ModVol Shadows & Decals (Static RE)

Measured statically from USA `1ST_READ.BIN` (`MK-51058 V1.005`, SHA-1 `dc0bda1431d97223885a22c68f7ddb3524757895`). **[static]** = verified in disassembly; **[runtime]** = requires live TA dump / framebuffer check.

## 1. Custom 2-Band Cel / Toon Renderer (`0x8C293B3C..0x8C2957A4`) **[static]**

JGR replaces Ninja's default chunk lighting with a custom Store-Queue TA cel-shading module linked at `0x8C293B3C..0x8C2957A4` (uses `QACR0`/`QACR1` at `0xFF000038`/`0xFF00003C` streaming directly to `0xE0000000`):

| Address | Role | Details |
|---|---|---|
| `0x8C293B3C(x,y,z)` | Toon light dir + screen cache | Writes dir `(x,y,z)` to `0x8C344E68+0x00..0x08`, and caches `(dist*ax, dist*ay, cx, cy)` from `_nj_screen_` (`0x8C32E0F8`) + `_nj_aspect_x_/y_` (`0x8C32E12C/E130`) at `+0x24..0x30`. |
| `0x8C293B74(int, amb)` | Toon light intensity & ambient | Writes `(-int, amb)` to `0x8C344E68+0x0C/+0x10`. |
| `0x8C293B82(hi_argb, sh_argb)` | Toon highlight / shadow color | Normalizes ARGB bytes (`÷ 255.0f`) into `0x8C344EA8` (highlight) and `0x8C344EB8` (shadow). Callers commonly pass `0xFF5F7597` (cool blue-grey shadow tint for characters/rivals/police) or `0xFF808080` (neutral). |
| `0x8C294322(model)` | Toon model draw | Slot `[0]` of `jtCnk` draw table (`0x8C1CCF00`). Calls `0x8C294208` -> `0x8C294120`. Also called directly at `0x8C0BFC28`, `0x8C0BFCCC`, `0x8C0BFD7A`. |
| `0x8C294336(obj)` | Toon object-tree draw | Walks `NJS_CNK_OBJECT` flags (`& 7 == 7`, `& 8` = skip eval, `& 16` = skip child), invokes `0x8C294208`. 23 direct callers (`0x8C022728`, `0x8C023B1A`, `0x8C025F88`, `0x8C026198`, ...). |
| `0x8C294120` | VList dispatcher | Dispatches Ninja chunk vlist type `41` (`0x29`, `NJD_CV_VN`) -> `0x8C2956E0`, type `34` (`0x22`, `NJD_CV_P`) -> `0x8C2957A4`. |
| `0x8C2956E0` | `NJD_CV_VN` toon vertex kernel | `r4 = 0x8C344E68` struct (below). `fv4 = xmtrx * pos`; `fr3 = dot(light_dir, normal)` (`fipr fv12, fv0`); `inv_z = 1.0f / fv4.z`; `sx = cx + fv4.x * inv_z * (dist*ax)`; `sy = cy + fv4.y * inv_z * (dist*ay)`; binary 2-band step `lit_flag = (dot(N, L) > 0.0f) ? 1 : 0`. Writes 32-byte vertex struct for strip emission (`0x8C293C54` called after `0x8C294118` inside `0x8C294208`). |
| `0x8C2957A4` | `NJD_CV_P` vertex kernel | Same projection without normal/lighting. |

### Exact `toon_xform_vn` (`0x8C2956E0`) Parameter Struct (`r4 = 0x8C344E68`) **[static]**

| Offset | Type | Field |
|---|---|---|
| `+0x00..+0x0B` | `float[3]` | `light_dir` (transformed by `xmtrx` rotation) |
| `+0x0C` | `float` | `neg_intensity` |
| `+0x10` | `float` | `ambient` |
| `+0x14` | `u32` | `vtx_count` (`r1`) |
| `+0x18` | `u32` | **`src_vtx_ptr`** (`r3`, **24 B/vertex**: `float3 pos` at `+0x00..0x0B`, `float3 normal` at `+0x0C..0x17`) |
| `+0x1C` | `u32` | `dst_cached_ptr` (`r7`, `ocbi` invalidated) |
| `+0x20` | `u32` | `dst_sq_ptr` (`r2`, 32 B/vertex output) |
| `+0x24..+0x33` | `float[4]` | `(dist*ax, dist*ay, cx, cy)` |

*Note for outline extrusion:* At `toon_xform_vn@entry`, `r4` points to `0x8C344E68`. Reading `vtx_count` (`+0x14`) and `src_vtx_ptr` (`+0x18`) lets you extrude `pos += normal * delta` (or temporarily copy into a scratch buffer and swap `*(u32*)(r4+0x18)` so `PLAYER.AFS` RAM isn't permanently mutated across frames!). Also verify `0x8C294208(r4 = NJS_CNK_MODEL*)`: `*(u32*)r4` = `vlist`, `*(u32*)(r4+4)` = `plist` (where `NJD_CM_D` material diffuse sits right after `13 25 04 00`).

### `jtCnk` Draw Pipeline (`0x8C0B8B1C`)

Smilebit's master `jtCnkDrawMotion(obj, motion, draw_mode, frame)` = **`0x8C0B8B1C`** (`248` callers):
- Mode table `0x8C1CCF2C` maps `motion_type` (`0..8`, `"jtCnkShadowDrawMotion:Not Support Motion Type!!"` at `0x8C1CD114` / `0x8C0BFDF0`) to handlers `0x8C0B8BD4..0x8C0BA088` via `0x8C1CCFAC`.
- Core Ninja/custom draw callback table `0x8C1CCF00..0x8C1CCF28`:
  - `[0]` `0x8C294322` (custom toon draw)
  - `[1]` `0x8C234FC6` (Ninja Easy/vertex-buf draw, 16B stride)
  - `[2]` `0x8C235A5E` (Ninja Simple draw, 32B stride)
  - `[3]` `0x8C233E90` (64B stride draw)
  - `[4]` `0x8C235CD2` (`njCnkModDrawModel` -- modifier volume)
  - `[5..6]` `0x8C0BA380` / `0x8C0BA53C` (shadow modifier-volume builders)
  - `[7..8]` `0x8C0BA260` / `0x8C0BA2E0` (screen-offset + `1/W` depth-bias draw)
- Custom inline SH-4 Ninja matrix stack helpers live at `0x8C1032E0..0x8C1035xx` (67 `ftrv` instructions across `0x8C103200..0x8C104500`).

## 2. Cel-Outline Architecture (TA-Dump Verified, `ta_attract.000`) **[static + runtime TA]**

> [!IMPORTANT]
> **No single global inverted-hull outline extrusion float exists in `1ST_READ.BIN`.** Live TA capture (`ta_attract.000`, frame 3551, Gum jumping in Shibuya-cho) proves JGR renders character outlines as a **separate baked silhouette/hull sub-mesh inside `PLAYER.AFS`**, drawn through the same `0x8C294336` cel/toon pipeline right before the body strips:
> - **Outline pass (`731` verts):** `List 2` (`TRANSLUCENT`), `pcw=0x828C008A`, `isp=0xC8800000` (same cull mode as body, no cull flip), `tsp=0x9491A4C0` (**`8×8`** RGB565 twiddled), `tcw=0x080C00AC` (`vaddr=0x600560`), `base=0xFF360000` (only `8×8` header in the entire 953 KB frame!).
> - **Body pass (`1764` verts):** `List 2`, `pcw=0x828C008A`, `isp=0xC8800000`, `tsp=0x9491A4ED` (`256×256` VQ), `tcw=0xC80F6830` (`vaddr=0x7B4180`), 2-band colors `0xFFFFFFFF` (lit) and `0xFF8A8AAA` (shadow tint).
> - **Exact screen-space bounding boxes:**
>   - Outline (`0xFF360000`, `8×8`): `x[279.6, 407.7]`, `y[150.6, 314.2]`, `z[0.0292, 0.0394]`
>   - Body (`0xC80F6830`, `256×256`): `x[281.2, 406.4]`, `y[151.6, 312.9]`
>   - **Delta: `1.0–1.6 px` wider on every edge**, sitting slightly farther in `1/W` (`z=0.03452` vs `0.03465` on the torso) so only the outer rim shows.
> - **In `PLAYER.AFS[0]`:** 6 occurrences of `13 25 04 00 FF 36 00 00 7F 7F 7F FF` (`NJD_CM_D`, diffuse `0xFF360000`, followed by `0x08 0x34` texid + `0x41 0x03` strip chunk) at offsets `0x512C`, `0x720C`, `0x9310`, `0x10900`, `0x129E0`, `0x14AE4` (+ 1 at `0xB52DC`).
> - **Per-character outline color (Stage 1 `ta_stage1` capture):** **Beat** uses **untextured** `List 2`, `pcw=0x828C0082`, **`base=0xFF220002`** (while **Gum** uses `base=0xFF360000`, `pcw=0x828C008A`, `8×8` `0x080C00AC`). **Do NOT hardcode `== 0xFF360000`!** Match dark/near-black outline materials (e.g., `alpha == 0xFF && R <= 0x40 && G <= 0x20 && B <= 0x20`) or verify each character's `NJD_CM_D` diffuse in `PLAYER.AFS` / `ENEMY.AFS`.

Supporting static evidence:
- Scanning all `~1 MB` of app code (`0x8C010000..0x8C104540`) finds only **2** references to floats in `[1.01, 1.15]` (`0x8C06DC30` and `0x8C08B344`, both `1.1f`, unrelated gameplay).
- `njControl3D` (`0x8C27125C`) dominant flags across app code are `0x0` (158), `0x400` (101, `NJD_CONTROL_3D_SHADOW`), `0xC20` (22), `0x2000` (11, `NJD_CONTROL_3D_NO_CULLING`).

**Implementation note for Character Outline Thickness (`1x / 2x / 3x`):**
- `0x8C294322`, `0x8C294336`, `0x8C294208`, `0x8C2956E0`, and `0x8C2957A4` are all verified entries in `jgr.functions.json` (`0x8C294120` is internal).
**Exact Inverted-Hull Pair Geometry (`PLAYER.AFS` verified across `PLAY[0,2,4]`):**
- In `NJD_CV_VN` (`0x29`, 24 B/vtx: `float3 pos`, `float3 normal`) chunks, the **first half `v[0..n/2-1]`** is the body (outward `+N`), and the **second half `v[n/2..n-1]`** is the baked `1×` inverted-hull outline (**negated inward normal `-N`**, offset outward by **`≈ 0.095–0.100` local units along `-b.n`**!):
  - `PLAY[0]` (Gum): `32` paired chunks, `629` pairs — median outward `(-b.n) = +0.0933` (`99.0%` positive)
  - `PLAY[2]` (Beat): `28` paired chunks, `619` pairs — median outward `(-b.n) = +0.0978` (`100.0%` positive)
  - `PLAY[4]`: `21` paired chunks, `718` pairs — median outward `(-b.n) = +0.0884` (`100.0%` positive)
- **Exact `1x / 2x / 3x` extrusion math in `toon_xform_vn@entry` (`0x8C2956E0`):**
  > [!IMPORTANT]
  > **Extrude along `-normal` (NOT `+normal`!)** — outline normals point **inward**! Extruding by `+normal` **shrinks** the hull inward instead of thickening it!
  - Only modify the **outline** half `v[k + n/2]` when `(n & 1) == 0` and `dot(n[k], n[k + n/2]) < -0.9f`:
    `pos[k + n/2] -= n[k + n/2] * ((scale - 1.0f) * 0.095f);`
    (`1x = +0.000` -> stock `0.095`; `2x = +0.095` -> exact double `0.190`; `3x = +0.190` -> exact triple `0.285`).
  - Completely **character-independent** (works regardless of Gum `0xFF360000`, Beat `0xFF220002`, or any rival/NPC diffuse color). Note: copy to a scratch buffer and restore `*(u32*)(r4+0x18)` so `PLAYER.AFS` RAM is never permanently mutated.
- **Modifier-volume shadows verified live:** `ta_attract.000` = `175` List 1 + `1` List 3; `ta_stage1` = `156` ModVol headers (`cull=0`, `vsz=16`).
- **Live `3x` outline verification (`run_orbit_3x`):** `toon_draw_model` / `toon_xform_vn@entry` fired **`24,276` times** with zero exploded vertices and zero cross-frame mutation (prior subtlety was caused by `+N` direction / small `0.025f` step; switch to `-n[k+h] * ((scale-1)*0.095f)`).

## 3. Modifier-Volume Shadows **[static]**

Fully located:
- **`0x8C0BA364(dir*, length)`**: sets shadow extrusion direction vector `0x8C2F6824` (3 floats) and length scalar `0x8C2F6830` (float). Observed callers:
  - `0x8C020684`: `length = 500.0f` (`0x8C0206D0`) -- main character/sun shadow
  - `0x8C022342`: `length = 30.0f` (`0x8C0225B8`) -- short shadow
  - Other callers: `0x8C025C08`, `0x8C0263F4`, `0x8C04BF54`, `0x8C09D72E/DA/EA`, `0x8C0B3A2E`, `0x8C0E8D88`, `0x8C0F665A`.
- **`0x8C0BA380`** (slot `0x8C1CCF14`): handles Ninja chunk vertex type `58` (`NJD_CV_VN_SH`). Transforms base vertices into scratch buffer `0x8CFC0008` (`0x8C22F33C`), calls **`0x8C104198(0x8CFC0008, count, 0x8C2F6824, *(0x8C2F6830))`** to emit extruded vertices (`v' = v + dir * len`), checks near-Z against `1.0f` via `0x8C104120`, builds silhouette cap/wall strips into `0x8CFC8000` (chunk header `56` = modifier volume) via `0x8C103E80`, and submits with **`0x8C235CD2` (`njCnkModDrawModel`)** under identity matrix.
- **`0x8C0BA53C`** (slot `0x8C1CCF18`): secondary modifier-volume path using `0x8C2F6834` (setter `0x8C0BA51C`, 23 callers) and `0x8C1CCFF8` (`30.0, 10.0, 30.0`, setter `0x8C0BA528`).
- **`0x8C235CE6`** (5 callers: `0x8C03140A`, `0x8C0396AA`, `0x8C0CC8B4`, `0x8C0CD322`, `0x8C0F48B6`): related modvol/shadow draw helper.

## 4. Depth / `1/W` Bias & Wall Graffiti Decal Candidates **[static; runtime verify]**

App code mutates Ninja's transformed vertex buffer `_nj_vertex_buf_` (**`0x8CE00000`**) at only **10 code sites** (`0x8C0B9850..0x8C0B9964`, `0x8C0BA260/E0`, `0x8C02F000`, `0x8C02F064`, `0x8C02F1B0`, `0x8C02F320`):
- **`0x8C0B9850` / `0x8C0B98AC` / `0x8C0B9908`**: transforms via `0x8C234FC6` (16B) / `0x8C235A5E` (32B) / `0x8C233E90` (64B), rewrites `inv_z = -inv_z / fr15` (depth-range/bias remap), and resubmits.
- **`0x8C0BA260` / `0x8C0BA2E0`** (via `0x8C0BA244`, storing `(dx, dy, dz)` at `0x8C2F6818`): shifts screen `(x += dx, y += dy)` and applies PowerVR `1/W` bias: `inv_z = inv_z / (1.0f - dz * inv_z)`.
- **`0x8C02F320`**: identical `1/W` bias formula (`inv_z / (1.0f - dz * inv_z)`).
- **`0x8C02F000`** (called by `0x8C02F0E4` inside `0x8C02F064`, 8 callers in `0x8C03425C..0x8C034D1C`): divides `inv_z /= fr15` (`1/W` bias for decals/overlays).

**[runtime]** Confirm in a live stage TA dump which of these (`0x8C02F064` / `0x8C0BA244` vs direct `njDrawPolygon` / `0x8C234FDA`) draws wall graffiti decals, so Z-fighting doesn't appear at higher internal resolutions (`2x-8x`).

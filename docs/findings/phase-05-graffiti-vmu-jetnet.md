# Phase 05 -- Custom Graffiti Format, VMU Save Layout & Jet.net Fail-Out (Static RE)

Measured statically from USA `1ST_READ.BIN` (`MK-51058 V1.005`, SHA-1 `dc0bda1431d97223885a22c68f7ddb3524757895`).

## 1. Jet.net Online Hand-Off & Fail-Out **[static]**

Fully located:
- **`main` (`0x8C014134`)** calls **`0x8C2A3AE6`** when exiting with `0x8C285900() == 6` (Dream Passport / Jet.net boot request).
- **`0x8C2A3AE6`** calls **`0x8C2A3A80`** with:
  - Directory string `"/"` at `0x8C2A7390`
  - Filename string `"sg_dpldr.bin"` at `0x8C2A7394`
- **`0x8C2A3A80`** executes the standard Shinobi chain-load sequence:
  1. `gdFsChangeDir("/")` (`0x8C284F50`)
  2. `gdFsOpen("sg_dpldr.bin", ...)` (`0x8C28584A`)
  3. `gdFsGetFileSize` (`0x8C284FBA`)
  4. `gdFsRead` (`0x8C285092`) into `dest`
  5. `gdFsClose` (`0x8C284F68`)
  6. Calls game teardown `0x8C014018`
  7. Jumps to `dest` (`SG_DPLDR.BIN` = `MAIGO Ver.1.103`, which loads `2_DP.BIN` = Dream Passport v2 / ACCESS NetFront).

**Port recommendation:** Hook `0x8C2A3AE6` (or `0x8C2A3A80`) to return cleanly / display an offline notice and return to the Garage/title loop instead of jumping into un-recompiled `SG_DPLDR.BIN` / `2_DP.BIN`. Do **not** add `[[relocations]]` for `SG_DPLDR.BIN`, `MAIGO.BIN`, or `2_DP.BIN`.

## 2. VMU Save Identifiers & Directory Layout **[static]**

Located in `1ST_READ.BIN` at `0x8C173AAC..0x8C173B87`:

| 12-byte VMU Dir Filename (`0x8C173AAC..`) | Alt / Display Key (`0x8C173AFA..`) | Description String | Address |
|---|---|---|---|
| `JETGRIND_SYS` | `JET_SYSTEM` | `JETGRINDRADIO SYSTEM` | `0x8C173AAC` / `0x8C173B05` |
| `JETGRIND_SMA` | `JET_GRAFFITI_S` | `JETGRINDRADIO SMALL` | `0x8C173AB8` / `0x8C173B1A` |
| `JETGRIND_LAR` | `JET_GRAFFITI_L` | `JETGRINDRADIO LARGE` | `0x8C173AC4` / `0x8C173B3D` |
| `JETGRIND_XLA` | `JET_GRAFFITI_X` | `JETGRINDRADIO XLARGE` | `0x8C173AD0` / `0x8C173B60` |
| `JETGRIND_NET` | *(Jet.net config)* | -- | `0x8C173AE0` |
| `JETGRIND__VM` | *(VMU check/marker)* | -- | `0x8C173AED` |

Standard Dreamcast VMU (`128 KB` = `256` × `512 B` blocks; root @ block `255`, FAT @ block `253`, directory @ block `254..`). Existing `vmu_run06.bin` has no saved files yet (`2` non-zero system blocks). Note: `EXEC_FILE` string at `0x8C173B87` (used for Dream Passport / VMU DLC launch); save icon/VMS header offset in `buSaveFile` saves uses the standard Dreamcast 640 B+ VMS header (`desc_vmu` 16B + `desc_dc` 32B + `app_id` 16B + icon/eyecatch/data).

## 3. Custom Graffiti Texture Format (`GRF.AFS` & `MARKEDIT.AFS`) **[static]**

### `JETRADIO/GRF.AFS` (127 entries, no name table) — Complete Size & Pixel-Format Map

| Size (bytes) | Count | Dimensions / Format | Evidence |
|---|---|---|---|
| **`32,768`** (`0x8000`) | 34 | **`128 × 128`**, **`ARGB4444`** (`2 Bpp`), **uncompressed** | Bimodal alpha nibble `nib3`: e.g. `[73]` has `8,213` × `0` (transparent bg `0x0002`), `7,469` × `15` (opaque `0xF000`/`0xFEE0`/`0xFFF0`), `30–79` × `1..14` (AA brush edges). |
| **`65,536`** (`0x10000`) | 35 | **`256 × 128`**, **`ARGB4444`** (`2 Bpp`), **uncompressed** | Stride check on `[3]`: `w=256` gives `h_diff=3036, v_diff=2820` vs `w=128` giving `h_diff=1452, v_diff=6089` (proves `256×128`). Mix of `0x0000` bg, `0x5FE0`, `0xFFFF`. |
| **`131,072`** (`0x20000`) | 34 | **`256 × 256`**, **`ARGB4444`** (`2 Bpp`), **uncompressed** | Bimodal alpha nibble `nib3` on `[5]`: `14,421` × `0` (`0x0FFF` transparent bg), `46,816` × `15` (opaque `0xF000`/`0xFE00`/`0xFF00`). |
| **`67,616`** (`0x10820`) | 20 | **`512 × 512` `GBIX`+`PVRT` `VQ`** (`typ=0x03`, `fmt=0x01` `RGB565` or `0x02` `ARGB4444`) | `32 B` header + `2,048 B` VQ codebook + `65,536 B` index = `67,616 B` exact (`[107..126]`). |
| `23,904` (`0x5D60`) | 4 | Uncompressed `ARGB4444` preset/tag blob (trailing zeros) | Entries `[0,1,2,4]`; full `nib3` `0..15` range. |

### `JETRADIO/MARKEDIT.AFS` (2 entries)
- `[0]` `1,648,832 B`: `GBIX` PVR bank for the graffiti editor UI.
- `[1]` `49,559 B`: pointer-fixup scene blob (`0x8C90A60C`).

### v0.2.0 PNG-to-VMU Importer Roadmap Notes
- Target sizes match JGR's three graffiti slots verbatim: **Small `128×128`**, **Large `256×128`**, **XLarge `256×256`**, **`ARGB4444`** (`16-bit LE`: `(a4<<12)|(r4<<8)|(g4<<4)|b4`, where `a4=0` = transparent background).
- **[runtime / v0.2.0]** Before shipping the importer, capture one real saved `JETGRIND_SMA` / `JETGRIND_LAR` / `JETGRIND_XLA` file inside `vmu_a1.bin` to confirm: (a) linear row-major vs Morton-twiddled pixel order, (b) exact VMS save block header + CRC-16, and (c) whether the VMU file stores raw `ARGB4444` or zlib/RLE-compressed `ARGB4444` (`JETGRIND_SMA` / `LAR` / `XLA`).

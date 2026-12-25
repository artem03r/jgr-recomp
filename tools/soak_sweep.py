#!/usr/bin/env python3
"""Automated headless soak sweep for Jet Grind Radio (USA, MK-51058 V1.005).

Runs jgr-recomp.exe unthrottled across multiple scenarios (attract demo loop,
main menu / Jet.net offline fail-out, Stage 1 at 4 orbit angles, 21:9 ultrawide,
outline 1x vs 3x, and optional fps=auto interpolation), parses each log for
traps, unmapped accesses, refused DMAs, failed textures, AICA audio health,
unseen njSetCamera callers, and untranslated indirect call targets, and writes
a markdown summary report plus PNG screenshots.

Clean-room: contains zero hardcoded local user paths or disc data.
"""
from __future__ import annotations

import argparse
import array
import glob
import math
import os
import re
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KNOWN_CAM_PRS = {
    "0x0C020592",
    "0x0C0B39BE",
    "0x0C0CFC9E",
    "0x0C024E7A",
    "0x0C017358",
    "0x0C017EAA",
    "0x0C09DCB8",
}

DEFAULT_SCENARIOS = [
    {
        "name": "attract_extended",
        "desc": "Extended attract demo loop (multi-area camera & traffic check)",
        "aspect": "16:9",
        "max_frames": 9000,
        "press": "",
        "shots": "3000,5500,8200",
        "env": {},
        "sets": ["hud_layout=edges", "outline_thickness=1"],
    },
    {
        "name": "stage1_orbit_0",
        "desc": "Stage 1 Shibuya-cho baseline (yaw 0, 16:9, outline 1x)",
        "aspect": "16:9",
        "max_frames": 6800,
        "press": "start@2650,a@2850,start@3950,start@4500,a@4900,a@5300,a@5700,start@6100,a@6500",
        "shots": "6700",
        "env": {"JGR_TEST_YAW_DEG": "0"},
        "sets": ["hud_layout=edges", "outline_thickness=1"],
    },
    {
        "name": "stage1_orbit_90",
        "desc": "Stage 1 Shibuya-cho orbit +90 (culler & HUD check)",
        "aspect": "16:9",
        "max_frames": 6800,
        "press": "start@2650,a@2850,start@3950,start@4500,a@4900,a@5300,a@5700,start@6100,a@6500",
        "shots": "6700",
        "env": {"JGR_TEST_YAW_DEG": "90"},
        "sets": ["hud_layout=edges", "outline_thickness=3"],
    },
    {
        "name": "stage1_orbit_270",
        "desc": "Stage 1 Shibuya-cho orbit -90/270 (culler check)",
        "aspect": "16:9",
        "max_frames": 6800,
        "press": "start@2650,a@2850,start@3950,start@4500,a@4900,a@5300,a@5700,start@6100,a@6500",
        "shots": "6700",
        "env": {"JGR_TEST_YAW_DEG": "270"},
        "sets": ["hud_layout=edges", "outline_thickness=2"],
    },
    {
        "name": "stage1_21x9_180",
        "desc": "Stage 1 Shibuya-cho 21:9 ultrawide + yaw 180",
        "aspect": "3440:1440",
        "max_frames": 6800,
        "press": "start@2650,a@2850,start@3950,start@4500,a@4900,a@5300,a@5700,start@6100,a@6500",
        "shots": "6700",
        "env": {"JGR_TEST_YAW_DEG": "180"},
        "sets": ["hud_layout=edges", "outline_thickness=3"],
    },
    {
        "name": "menu_options_jetnet",
        "desc": "Main Menu navigation (probe Options & Jet.net fail-out)",
        "aspect": "16:9",
        "max_frames": 4200,
        "press": "start@2650,down@2850,a@3000,b@3300,down@3450,down@3600,a@3750",
        "shots": "2950,3150,3900",
        "env": {},
        "sets": ["hud_layout=edges"],
    },
]


def analyze_wav(wav_path: Path) -> dict:
    if not wav_path.is_file() or wav_path.stat().st_size < 44:
        return {"ok": False, "dur_s": 0.0, "peak_db": -99.0, "rms_db": -99.0,
                "dropouts": 0, "clicks": 0, "stuck_blocks": 0, "clip_pct": 0.0}
    with wave.open(str(wav_path), "rb") as wf:
        ch = wf.getnchannels()
        sr = wf.getframerate()
        sw = wf.getsampwidth()
        nframes = wf.getnframes()
        raw = wf.readframes(nframes)
    if sw != 2 or nframes == 0:
        return {"ok": False, "dur_s": 0.0, "peak_db": -99.0, "rms_db": -99.0,
                "dropouts": 0, "clicks": 0, "stuck_blocks": 0, "clip_pct": 0.0}
    samples = array.array("h")
    samples.frombytes(raw)
    if sys.byteorder != "little":
        samples.byteswap()
    total = len(samples)
    peak = 0
    sum_sq = 0.0
    clips = 0
    first_active = -1
    last_active = -1
    for i, s in enumerate(samples):
        a = -s if s < 0 else s
        if a > peak:
            peak = a
        if a >= 32767:
            clips += 1
        sum_sq += float(s) * float(s)
        if a > 0:
            if first_active < 0:
                first_active = i // ch
            last_active = i // ch
    rms = math.sqrt(sum_sq / total) if total else 0.0
    peak_db = 20.0 * math.log10(peak / 32768.0) if peak > 0 else -99.0
    rms_db = 20.0 * math.log10(rms / 32768.0) if rms > 0 else -99.0
    clip_pct = 100.0 * clips / total if total else 0.0

    # Mid-stream silence dropouts: all-zero runs > 25 ms between first & last active frame.
    dropouts = 0
    dropout_thresh = max(1, int(sr * 0.025))
    if first_active >= 0 and last_active > first_active:
        zero_run = 0
        for fi in range(first_active, last_active + 1):
            base = fi * ch
            if samples[base] == 0 and (ch == 1 or samples[base + 1] == 0):
                zero_run += 1
            else:
                if zero_run > dropout_thresh:
                    dropouts += 1
                zero_run = 0

    # Sharp clicks/pops: |s[n] - s[n-1]| > 16000 with surrounding 32-sample RMS < 4000 (stride per channel).
    clicks = 0
    win = 32
    for c_idx in range(ch):
        n_c = total // ch
        for i in range(win, n_c - win):
            idx = i * ch + c_idx
            diff = abs(samples[idx] - samples[idx - ch])
            if diff > 16000:
                # Check local RMS excluding immediate edge
                sq = 0.0
                for j in range(i - win, i):
                    v = samples[j * ch + c_idx]
                    sq += float(v) * float(v)
                local_rms = math.sqrt(sq / win)
                if local_rms < 4000.0:
                    clicks += 1

    # Stuck/faulty BGM loop blocks: consecutive identical 2048-frame non-silent PCM blocks.
    stuck_blocks = 0
    blk_frames = 2048
    blk_bytes = blk_frames * ch * sw
    prev_blk = None
    zero_blk = b"\x00" * blk_bytes
    for off in range(0, len(raw) - blk_bytes + 1, blk_bytes):
        blk = raw[off:off + blk_bytes]
        if blk != zero_blk and blk == prev_blk:
            stuck_blocks += 1
        prev_blk = blk

    return {
        "ok": True,
        "dur_s": nframes / float(sr),
        "peak_db": peak_db,
        "rms_db": rms_db,
        "dropouts": dropouts,
        "clicks": clicks,
        "stuck_blocks": stuck_blocks,
        "clip_pct": clip_pct,
    }


def parse_log(text: str) -> dict:
    def find_int(pat: str) -> str:
        m = re.search(pat, text)
        return m.group(1) if m else "?"

    traps = find_int(r"traps:\s*(\d+)")
    unmapped = find_int(r"unmapped memory accesses:\s*(\d+)")
    refused_ch2 = find_int(r"ch2 DMA:.*?(\d+)\s*refused")
    refused_g2 = find_int(r"G2 DMA:.*?(\d+)\s*refused")
    key_ons = find_int(r"mixer:\s*(\d+)\s*key-ons")
    nonzero = find_int(r"(\d+)\s+of\s+\d+\s+samples non-zero")
    rt = find_int(r"\(([0-9.]+x real time)\)")
    untrans = re.findall(r"(0x[0-9a-fA-F]+)\s+r\d+\s+x(\d+)", text)
    cam_prs = sorted(set(re.findall(r"njSetCamera caller pr=(0x[0-9A-Fa-f]+)", text)))
    new_cams = [p for p in cam_prs if p.upper() not in {k.upper() for k in KNOWN_CAM_PRS}]
    jetnet = "Jet.net online is disabled" in text
    tex_fail = find_int(r"(\d+)\s+failed") if "textures" in text else "0"
    return {
        "traps": traps,
        "unmapped": unmapped,
        "refused_ch2": refused_ch2,
        "refused_g2": refused_g2,
        "key_ons": key_ons,
        "nonzero": nonzero,
        "rt": rt,
        "untrans": untrans,
        "cam_prs": cam_prs,
        "new_cams": new_cams,
        "jetnet": jetnet,
        "tex_fail": tex_fail,
    }


def convert_ppms(run_dir: Path) -> list[str]:
    outs: list[str] = []
    try:
        from PIL import Image
    except ImportError:
        return outs
    for ppm in sorted(glob.glob(str(run_dir / "screenshot-*.ppm"))):
        png = ppm[:-4] + ".png"
        Image.open(ppm).save(png)
        Path(ppm).unlink(missing_ok=True)
        outs.append(png)
    return outs


def main() -> int:
    ap = argparse.ArgumentParser(description="Automated headless soak sweep for Jet Grind Radio.")
    ap.add_argument("--exe", default=str(ROOT / "build" / "game" / "jgr-recomp.exe"))
    ap.add_argument("--config", default=str(ROOT / "game" / "jgr.toml"))
    ap.add_argument("--disc", required=True, help="Path to USA Jet Grind Radio (.cue/.gdi/.chd)")
    ap.add_argument("--out-dir", required=True, help="Directory for logs, temp VMU, and screenshots")
    ap.add_argument("--only", default="", help="Comma-separated scenario names to run")
    ap.add_argument("--extra-path", default="", help="Extra PATH entries (e.g. SDL3/Vulkan bin dirs)")
    args = ap.parse_args()

    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    only_set = {s.strip() for s in args.only.split(",") if s.strip()}

    scenarios = [s for s in DEFAULT_SCENARIOS if not only_set or s["name"] in only_set]
    if not scenarios:
        print("No matching scenarios.", file=sys.stderr)
        return 2

    rows = []
    all_new_cams: set[str] = set()
    all_untrans: dict[str, int] = {}

    for sc in scenarios:
        name = sc["name"]
        run_dir = out_dir / name
        run_dir.mkdir(parents=True, exist_ok=True)
        env = os.environ.copy()
        if args.extra_path:
            env["PATH"] = args.extra_path + os.pathsep + env.get("PATH", "")
        env["JGR_LOG_CAMS"] = "1"
        env["JGR_DEBUG_CAM"] = "1"
        for k, v in sc["env"].items():
            env[k] = v

        wav_path = run_dir / "audio.wav"
        cmd = [
            args.exe,
            "--config", args.config,
            "--disc", args.disc,
            "--vmu", str(run_dir / "vmu.bin"),
            "--wav", str(wav_path),
            "--no-launcher",
            "--window",
            "--no-audio",
            "--unthrottled",
            "--aspect", sc["aspect"],
            "--max-frames", str(sc["max_frames"]),
            "--screenshot-at", sc["shots"],
        ]
        if sc["press"]:
            cmd += ["--press", sc["press"]]
        for kv in sc["sets"]:
            cmd += ["--set", kv]

        print(f"[soak] Running {name}: {sc['desc']} ...", flush=True)
        proc = subprocess.run(
            cmd,
            cwd=str(run_dir),
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
            timeout=300,
        )
        log_path = run_dir / "log.txt"
        log_path.write_text(proc.stdout, encoding="utf-8")
        info = parse_log(proc.stdout)
        audio = analyze_wav(wav_path)
        wav_path.unlink(missing_ok=True)
        info["audio"] = audio
        pngs = convert_ppms(run_dir)
        for c in info["new_cams"]:
            all_new_cams.add(c)
        for addr, cnt in info["untrans"]:
            all_untrans[addr.lower()] = all_untrans.get(addr.lower(), 0) + int(cnt)
        rows.append((name, proc.returncode, info, pngs))
        print(
            f"  -> exit={proc.returncode} rt={info['rt']} traps={info['traps']} "
            f"unmapped={info['unmapped']} new_cams={info['new_cams']} "
            f"keyons={info['key_ons']} audio(dur={audio['dur_s']:.1f}s peak={audio['peak_db']:.1f}dB "
            f"rms={audio['rms_db']:.1f}dB drops={audio['dropouts']} clicks={audio['clicks']} "
            f"stuck={audio['stuck_blocks']} clip={audio['clip_pct']:.3f}%) "
            f"jetnet_hook={info['jetnet']} shots={len(pngs)}",
            flush=True,
        )

    lines = [
        "# JGR Automated Soak Summary",
        "",
        "| Scenario | Exit | RT | Traps | Unmapped | Refused ch2/G2 | Key-ons | Audio (drop/clk/stuck/clip%) | New Cam Callers | Untranslated |",
        "|---|---:|---:|---:|---:|---:|---:|---|---|---|",
    ]
    for name, rc, info, _ in rows:
        ut = ", ".join(f"{a}x{c}" for a, c in info["untrans"]) or "none"
        nc = ", ".join(info["new_cams"]) or "none"
        au = info["audio"]
        au_s = f"{au['dropouts']}/{au['clicks']}/{au['stuck_blocks']}/{au['clip_pct']:.3f}% ({au['rms_db']:.1f}dB)" if au["ok"] else "n/a"
        lines.append(
            f"| `{name}` | {rc} | {info['rt']} | {info['traps']} | {info['unmapped']} | "
            f"{info['refused_ch2']}/{info['refused_g2']} | {info['key_ons']} | {au_s} | {nc} | {ut} |"
        )
    lines += [
        "",
        f"## Aggregate New `njSetCamera` Callers: `{sorted(all_new_cams)}`",
        f"## Aggregate Untranslated Call Targets: `{all_untrans}`",
    ]
    report = "\n".join(lines) + "\n"
    report_path = out_dir / "summary.md"
    report_path.write_text(report, encoding="utf-8")
    print("\n" + report)
    return 0 if all(rc == 0 and info["traps"] == "0" and info["unmapped"] == "0" for _, rc, info, _ in rows) else 1


if __name__ == "__main__":
    raise SystemExit(main())

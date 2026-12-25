// Jet Grind Radio (USA, MK-51058 V1.005): port registration, idle skip,
// Hor+ widescreen (avoiding Vert- trap in njSetCamera), 4:3-safe HUD rule,
// Jet.net offline fail-out, and Phase 02-04 hook scaffolding.
// Verified addresses and RE notes: docs/GAME-INTERNALS.md, docs/findings/.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "dream/runtime/system.h"
#include "dreamcomp/hook.h"
#include "dreamcomp/idle.h"
#include "dreamcomp/port.h"
#include "dreamcomp/settings.h"

namespace {

// --- Ninja screen / projection globals (docs/findings/phase-03-widescreen-hud.md) ---
constexpr std::uint32_t kNjScreenDistAddr = 0x8C32E0F8u;
constexpr std::uint32_t kNjAspectXAddr    = 0x8C32E12Cu;
constexpr std::uint32_t kNjAspectYAddr    = 0x8C32E130u;
constexpr float kAspect4x3 = 4.0f / 3.0f;
constexpr float kMaxAspect = 32.0f / 9.0f;

// --- Idle skip (dreamcomp/docs/HOOKS.md exact JGR constants) ---
dreamcomp::IdleWait g_wait{
    .return_pc = 0x0C226240u,
    .flag = 0x8C32DBB0u,
    .pass_cycles = 22u,
};

// --- Widescreen & diagnostic state ---
float g_target_aspect = kAspect4x3;
float g_ax_scale = 1.0f;  // (4/3) / aspect when Hor+ active, 1.0f when 4:3
bool g_widescreen_active = false;
bool g_in_overlay = false;
bool g_log_cams = false;
bool g_jetnet_warned = false;

// Small dedupe table for optional JGR_LOG_CAMS=1 caller tagging (no alloc on hot path)
constexpr int kMaxSeenCams = 64;
std::uint32_t g_seen_cam_prs[kMaxSeenCams]{};
int g_seen_cam_count = 0;

void record_cam_caller(std::uint32_t pr) {
    if (!g_log_cams)
        return;
    for (int i = 0; i < g_seen_cam_count; ++i) {
        if (g_seen_cam_prs[i] == pr)
            return;
    }
    if (g_seen_cam_count < kMaxSeenCams) {
        g_seen_cam_prs[g_seen_cam_count++] = pr;
        std::fprintf(stderr, "[jgr] njSetCamera caller pr=0x%08X (#%d, overlay=%d)\n",
                     pr, g_seen_cam_count, g_in_overlay ? 1 : 0);
    }
}

void apply_widescreen(dream::System& sys, float aspect) {
    if (!std::isfinite(aspect) || aspect <= kAspect4x3 + 0.005f) {
        g_target_aspect = kAspect4x3;
        g_ax_scale = 1.0f;
        g_widescreen_active = false;
    } else {
        g_target_aspect = std::clamp(aspect, kAspect4x3, kMaxAspect);
        g_ax_scale = kAspect4x3 / g_target_aspect;
        g_widescreen_active = true;
    }
    dream::Memory& m = sys.memory;
    dreamcomp::write_f32(m, kNjAspectXAddr, g_ax_scale);
    dreamcomp::write_f32(m, kNjAspectYAddr, 1.0f);
}

void on_port_start(dream::System& /*sys*/, dreamcomp::Settings& /*settings*/) {
    g_target_aspect = kAspect4x3;
    g_ax_scale = 1.0f;
    g_widescreen_active = false;
    g_in_overlay = false;
    g_seen_cam_count = 0;
    g_jetnet_warned = false;
    g_log_cams = (std::getenv("JGR_LOG_CAMS") != nullptr);
}

void on_port_vblank(dream::System& /*sys*/, dreamcomp::Settings& /*settings*/) {}

const dreamcomp::PortInfo kInfo = [] {
    dreamcomp::PortInfo p;
    p.id = "jgr";
    p.title = "Jet Grind Radio";
    p.players = 1;
    p.show_mods = false;
    p.default_fps = "60";  // native 30 FPS gameplay; 60 = paced native, no forced interpolation

    p.widescreen = &apply_widescreen;
    p.widescreen_anamorphic = true;
    p.max_aspect = kMaxAspect;

    // Initial HUD rule matching Stage 1 ta_stage1 (L2, z=1.0, points top-left / timer top-right).
    p.hud.enabled = true;
    p.hud.min_shared = 2;
    p.hud.overlay_z = 0.5f;
    p.hud.full_width = 600.0f;
    p.hud.polygons = true;
    p.hud.polygon_min_z = 0.5f;
    p.hud.packed_polygons_only = false;
    p.hud.backdrop_cover = 0.6f;
    p.hud.allow_edges = false;

    p.on_start = &on_port_start;
    p.on_vblank = &on_port_vblank;
    return p;
}();

dreamcomp::RegisterPort g_register(kInfo);

}  // namespace

// --- Idle skip ---
DC_HOOK_ENTRY(vsync_idle_cb) {
    g_wait.on_call(c, m);
    return false;
}

// --- Hor+ Widescreen & projection hooks ---
// njSetCamera (0x8C27A7C8) computes dist = (w / _nj_aspect_x_) / (2 * tan(ang / 2)).
// Restore ax=1.0f on entry so dist stays at the 4:3 value (preserves vertical FOV),
// then set ax=(4/3)/A on exit so horizontal projection and frustum culling widen cleanly.
DC_HOOK_ENTRY(nj_set_camera) {
    record_cam_caller(c.pr);
    if (g_widescreen_active) {
        dreamcomp::write_f32(m, kNjAspectXAddr, 1.0f);
        dreamcomp::write_f32(m, kNjAspectYAddr, 1.0f);
    }
    return false;
}

DC_HOOK_EXIT(nj_set_camera) {
    if (g_widescreen_active) {
        dreamcomp::write_f32(m, kNjAspectXAddr, g_ax_scale);
        dreamcomp::write_f32(m, kNjAspectYAddr, 1.0f);
    }
}

DC_HOOK_ENTRY(nj_set_aspect) {
    if (g_widescreen_active) {
        c.fr[4] = g_ax_scale;
        c.fr[5] = 1.0f;
    }
    return false;
}

DC_HOOK_ENTRY(nj_set_screen) { return false; }
DC_HOOK_EXIT(nj_set_screen) {}

DC_HOOK_ENTRY(overlay_cam_render) {
    g_in_overlay = true;
    return false;
}

DC_HOOK_EXIT(overlay_cam_render) { g_in_overlay = false; }

// --- Input / Camera / Scene / ModVol / Toon pass-through hooks (fast src-only iteration) ---
DC_HOOK_EXIT(input_poll) {}
DC_HOOK_ENTRY(pack_player_btns) { return false; }
DC_HOOK_EXIT(pack_player_btns) {}
DC_HOOK_ENTRY(scene_render) { return false; }
DC_HOOK_ENTRY(cam_apply_global) { return false; }
DC_HOOK_ENTRY(scene_cam_apply) { return false; }
DC_HOOK_ENTRY(modvol_shadow_set) { return false; }
DC_HOOK_ENTRY(toon_set_light) { return false; }
DC_HOOK_ENTRY(toon_draw_model) { return false; }
DC_HOOK_EXIT(toon_draw_model) {}
DC_HOOK_ENTRY(toon_xform_vn) { return false; }

// --- Jet.net offline fail-out (never jump into un-recompiled /sg_dpldr.bin) ---
DC_HOOK_ENTRY(jetnet_launch) {
    if (!g_jetnet_warned) {
        g_jetnet_warned = true;
        std::fprintf(stderr, "[jgr] Jet.net online is disabled in this native port.\n");
    }
    c.r[0] = 0u;
    return true;
}

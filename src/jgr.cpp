// Jet Grind Radio (USA, MK-51058 V1.005): port registration, idle skip,
// Hor+ widescreen (avoiding Vert- trap in njSetCamera), HUD anchoring,
// modern free-orbit camera (Right-Stick / Mouse yaw & pitch + zoom + camera-relative skating),
// character cel-outline thickness (1x/2x/3x), WASD+Mouse preset, and Jet.net offline fail-out.
// Verified addresses and RE notes: docs/GAME-INTERNALS.md, docs/findings/.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "dream/render/input.h"
#include "dream/runtime/host_ext.h"
#include "dream/runtime/system.h"
#include "dreamcomp/hook.h"
#include "dreamcomp/idle.h"
#include "dreamcomp/port.h"
#include "dreamcomp/settings.h"

namespace {

// --- Ninja screen / projection globals (docs/findings/phase-03-widescreen-hud.md) ---
constexpr std::uint32_t kNjAspectXAddr = 0x8C32E12Cu;
constexpr std::uint32_t kNjAspectYAddr = 0x8C32E130u;
constexpr float kAspect4x3 = 4.0f / 3.0f;
constexpr float kMaxAspect = 32.0f / 9.0f;
constexpr float kTwoPi = 6.28318530718f;
constexpr float kDegToRad = 0.01745329252f;
constexpr float kRadToBams = 65536.0f / kTwoPi;

// --- Input globals (docs/findings/phase-04-camera-controls.md) ---
constexpr std::uint32_t kInputBtnsAddr  = 0x8C2E48CCu;  // stride 0x0C: on, press, release
constexpr std::uint32_t kInputStickAddr = 0x8C2E488Cu;  // stride 0x10: angle, mag, x1, y1
constexpr std::uint32_t kBtnL = 0x00010000u;

// --- Camera & njSetCamera callers (docs/findings/phase-04-camera-controls.md, #34) ---
constexpr std::uint32_t kCallerGameplayCam = 0x0C020592u;  // 0x8C020580 cam_apply_global
constexpr std::uint32_t kCallerSceneCam    = 0x0C0B39BEu;  // 0x8C0B39A4 scene_cam_apply

// --- Active task pointer table (0x8C0B373C registers, 0x8C0B382E clears to 0 on unlink) ---
// Large/XL/tutorial directional graffiti QTE stick-flick tasks: 30 (0x8C03345C) & 89 (0x8C032968).
constexpr std::uint32_t kTaskTableAddr = 0x8C2E7114u;
constexpr std::uint32_t kQteTaskIdMain = 30u;
constexpr std::uint32_t kQteTaskIdAlt  = 89u;
// Playable stage/HUD tasks spawned by fn_0c0186c0 / fn_0c036556 (absent during Gum's
// letterboxed tutorial demo videos even though those reuse kCallerGameplayCam 0x0C020592).
constexpr std::uint32_t kGameplayHudTaskA = 34u;
constexpr std::uint32_t kGameplayHudTaskB = 86u;

inline bool is_graffiti_qte_active(dream::Memory& m) noexcept {
    return m.read32(kTaskTableAddr + kQteTaskIdMain * 4u) != 0u ||
           m.read32(kTaskTableAddr + kQteTaskIdAlt * 4u) != 0u;
}

inline bool is_playable_stage_active(dream::Memory& m) noexcept {
    return m.read32(kTaskTableAddr + kGameplayHudTaskA * 4u) != 0u ||
           m.read32(kTaskTableAddr + kGameplayHudTaskB * 4u) != 0u;
}

// --- Idle skip (dreamcomp/docs/HOOKS.md exact JGR constants) ---
dreamcomp::IdleWait g_wait{
    .return_pc = 0x0C226240u,
    .flag = 0x8C32DBB0u,
    .pass_cycles = 22u,
};

inline bool is_valid_ram_ptr(std::uint32_t addr) noexcept {
    const std::uint32_t lo = addr & 0x1FFFFFFFu;
    return lo >= 0x0C000000u && lo < 0x0D000000u;
}

// --- Widescreen state ---
float g_target_aspect = kAspect4x3;
float g_ax_scale = 1.0f;
bool g_widescreen_active = false;
int g_nj_set_camera_depth = 0;
bool g_in_overlay = false;
bool g_jetnet_warned = false;

// --- Camera state ---
struct CameraState {
    bool enabled = true;
    bool vertical_camera = false;
    bool invert_y = false;
    bool decouple_l_trigger = false;
    bool debug_log = false;
    bool log_cams = false;
    bool has_test_stick = false;
    std::int32_t test_stick_x = 0;
    std::int32_t test_stick_y = 0;
    float zoom_scale = 1.0f;       // 1.0 default, <1 closer, >1 wider
    float focus_dist = 28.0f;      // boom distance from player focus point
    float yaw_offset_rad = 0.0f;
    float pitch_offset_rad = 0.0f;
    float test_yaw_rad = 0.0f;
    float test_pitch_rad = 0.0f;
    float test_zoom = 0.0f;
    std::uint32_t vblank_counter = 0u;
    std::uint32_t aim_consumed_vb = 0xFFFFFFFFu;
    std::uint32_t orbited_vb = 0xFFFFFFFFu;
    std::uint32_t active_ttl = 0u;
    std::uint32_t cutscene_cooldown = 0u;
    std::uint32_t last_cam_pr = 0u;
    std::uint32_t orbit_hits = 0u;

    // Saved stock NJS_CAMERA (0x8C2E9930) fields restored unconditionally on vblank/entry
    bool has_saved_cam = false;
    std::uint32_t saved_cam_ptr = 0u;
    float saved_pos[3]{};
    float saved_dir[3]{};
};

CameraState g_cam;

// --- Cel-outline state ---
struct OutlineState {
    int thickness = 1;       // 1 = stock, 2 = 2x, 3 = 3x
    float step = 0.18f;      // bolder cel-ink step along inward -N normals (1x=stock, 2x/3x=clear jump)
    int test_override = 0;   // 0 = use setting, 1..3 = env override
    std::uint32_t saved_src_ptr = 0u;
    std::uint32_t outline_hits = 0u;
    std::vector<std::uint32_t> saved_indices;
    std::vector<float> saved_pos;
};

OutlineState g_outline;

constexpr int kMaxSeenCams = 64;
std::uint32_t g_seen_cam_prs[kMaxSeenCams]{};
int g_seen_cam_count = 0;

void record_cam_caller(std::uint32_t pr) {
    if (!g_cam.log_cams)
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

float parse_camera_zoom(const std::string& val) noexcept {
    if (val == "close")
        return 0.72f;
    if (val == "far")
        return 1.32f;
    if (val == "wide")
        return 1.65f;
    return 1.00f;
}

void load_env_knobs() {
    g_cam.log_cams = (std::getenv("JGR_LOG_CAMS") != nullptr);
    g_cam.debug_log = (std::getenv("JGR_DEBUG_CAM") != nullptr);
    if (const char* s = std::getenv("JGR_TEST_YAW_DEG"))
        g_cam.test_yaw_rad = std::strtof(s, nullptr) * kDegToRad;
    if (const char* s = std::getenv("JGR_TEST_PITCH_DEG"))
        g_cam.test_pitch_rad = std::strtof(s, nullptr) * kDegToRad;
    if (const char* s = std::getenv("JGR_TEST_ZOOM"))
        g_cam.test_zoom = std::clamp(std::strtof(s, nullptr), 0.5f, 2.0f);
    if (const char* s = std::getenv("JGR_CAM_DIST"))
        g_cam.focus_dist = std::clamp(std::strtof(s, nullptr), 4.0f, 120.0f);
    if (const char* s = std::getenv("JGR_OUTLINE_THICKNESS"))
        g_outline.test_override = std::clamp(std::atoi(s), 0, 3);
    if (const char* s = std::getenv("JGR_OUTLINE_STEP"))
        g_outline.step = std::clamp(std::strtof(s, nullptr), 0.0f, 0.5f);
    if (const char* s = std::getenv("JGR_TEST_STICK")) {
        int tx = 0, ty = 0;
        if (std::sscanf(s, "%d,%d", &tx, &ty) == 2) {
            g_cam.has_test_stick = true;
            g_cam.test_stick_x = std::clamp(tx, -128, 127);
            g_cam.test_stick_y = std::clamp(ty, -128, 127);
        }
    }
    if (const char* s = std::getenv("JGR_TEST_STICK_Y")) {
        g_cam.has_test_stick = true;
        g_cam.test_stick_x = 0;
        g_cam.test_stick_y = std::clamp(std::atoi(s), -128, 127);
    }
}

void sync_mouse_to_stick(bool independent_active) noexcept {
    auto& hc = dream::host::host_controls();
    if (hc.set_mouse_to_stick)
        hc.set_mouse_to_stick(!independent_active);
}

void restore_saved_cam(dream::Memory& m) noexcept {
    if (!g_cam.has_saved_cam)
        return;
    const std::uint32_t cam = g_cam.saved_cam_ptr;
    if (is_valid_ram_ptr(cam)) {
        dreamcomp::write_f32(m, cam + 0x00u, g_cam.saved_pos[0]);
        dreamcomp::write_f32(m, cam + 0x04u, g_cam.saved_pos[1]);
        dreamcomp::write_f32(m, cam + 0x08u, g_cam.saved_pos[2]);
        dreamcomp::write_f32(m, cam + 0x0Cu, g_cam.saved_dir[0]);
        dreamcomp::write_f32(m, cam + 0x10u, g_cam.saved_dir[1]);
        dreamcomp::write_f32(m, cam + 0x14u, g_cam.saved_dir[2]);
    }
    g_cam.has_saved_cam = false;
}

void restore_outline_vertices(dream::Memory& m) noexcept {
    if (g_outline.saved_indices.empty() || !is_valid_ram_ptr(g_outline.saved_src_ptr)) {
        g_outline.saved_indices.clear();
        return;
    }
    const std::uint32_t base = g_outline.saved_src_ptr;
    const std::size_t n = g_outline.saved_indices.size();
    for (std::size_t i = 0; i < n; ++i) {
        const std::uint32_t off = base + g_outline.saved_indices[i] * 24u;
        dreamcomp::write_f32(m, off + 0x00u, g_outline.saved_pos[i * 3u + 0u]);
        dreamcomp::write_f32(m, off + 0x04u, g_outline.saved_pos[i * 3u + 1u]);
        dreamcomp::write_f32(m, off + 0x08u, g_outline.saved_pos[i * 3u + 2u]);
    }
    g_outline.saved_indices.clear();
    g_outline.saved_pos.clear();
}

void consume_aim_for_tick(bool was_active) noexcept {
    if (g_cam.aim_consumed_vb == g_cam.vblank_counter)
        return;
    g_cam.aim_consumed_vb = g_cam.vblank_counter;
    auto& hc = dream::host::host_controls();
    if (!hc.consume_aim)
        return;
    const dream::host::AimInput aim = hc.consume_aim();
    if (!was_active)
        return;

    const float sens_norm =
        static_cast<float>(std::clamp(aim.mouse_sensitivity, 1, 100)) / 100.0f;
    float yaw_delta = 0.0f;
    float pitch_delta = 0.0f;

    if (aim.mouse_aim_active) {
        if (aim.mouse_dx != 0.0f)
            yaw_delta += aim.mouse_dx * (0.0012f + sens_norm * 0.0068f);
        if (aim.mouse_dy != 0.0f)
            pitch_delta += aim.mouse_dy * (0.0010f + sens_norm * 0.0055f);
    }
    if (aim.rstick_x != 0.0f) {
        const float rx = std::clamp(aim.rstick_x, -1.0f, 1.0f);
        yaw_delta += rx * (0.4f + 0.6f * std::fabs(rx)) * 0.055f;
    }
    if (aim.rstick_y != 0.0f) {
        const float ry = std::clamp(aim.rstick_y, -1.0f, 1.0f);
        pitch_delta += ry * (0.4f + 0.6f * std::fabs(ry)) * 0.045f;
    }

    if (yaw_delta != 0.0f) {
        // Empirical QA sign check (#39): +yaw orbits camera right (looking left), so subtract
        // yaw_delta so Mouse Right / Right-Stick Right turns the view RIGHT.
        g_cam.yaw_offset_rad -= yaw_delta;
        while (g_cam.yaw_offset_rad > kTwoPi * 0.5f)
            g_cam.yaw_offset_rad -= kTwoPi;
        while (g_cam.yaw_offset_rad < -kTwoPi * 0.5f)
            g_cam.yaw_offset_rad += kTwoPi;
    }

    if (!g_cam.vertical_camera && g_cam.test_pitch_rad == 0.0f) {
        g_cam.pitch_offset_rad = 0.0f;
    } else if (pitch_delta != 0.0f) {
        if (g_cam.invert_y)
            pitch_delta = -pitch_delta;
        g_cam.pitch_offset_rad = std::clamp(g_cam.pitch_offset_rad + pitch_delta, -0.35f, 0.85f);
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
    if (g_nj_set_camera_depth == 0) {
        dream::Memory& m = sys.memory;
        dreamcomp::write_f32(m, kNjAspectXAddr, g_ax_scale);
        dreamcomp::write_f32(m, kNjAspectYAddr, 1.0f);
    }
}

void on_port_start(dream::System& /*sys*/, dreamcomp::Settings& settings) {
    g_target_aspect = kAspect4x3;
    g_ax_scale = 1.0f;
    g_widescreen_active = false;
    g_nj_set_camera_depth = 0;
    g_in_overlay = false;
    g_seen_cam_count = 0;
    g_jetnet_warned = false;
    g_cam = CameraState{};
    g_outline = OutlineState{};
    load_env_knobs();
    g_cam.enabled = settings.get_bool("twin_stick_camera", true);
    g_cam.vertical_camera = settings.get_bool("vertical_camera", false);
    g_cam.invert_y = settings.get_bool("invert_y", false);
    g_cam.decouple_l_trigger = settings.get_bool("decouple_l_trigger", false);
    g_cam.zoom_scale =
        (g_cam.test_zoom > 0.1f) ? g_cam.test_zoom : parse_camera_zoom(settings.get("camera_zoom", "default"));
    g_outline.thickness =
        (g_outline.test_override > 0) ? g_outline.test_override
                                      : std::clamp(settings.get_int("outline_thickness", 1), 1, 3);
    sync_mouse_to_stick(false);
}

void on_port_vblank(dream::System& sys, dreamcomp::Settings& settings) {
    ++g_cam.vblank_counter;
    restore_saved_cam(sys.memory);
    restore_outline_vertices(sys.memory);

    g_cam.enabled = settings.get_bool("twin_stick_camera", true);
    g_cam.vertical_camera = settings.get_bool("vertical_camera", false);
    if (!g_cam.vertical_camera && g_cam.test_pitch_rad == 0.0f)
        g_cam.pitch_offset_rad = 0.0f;
    g_cam.invert_y = settings.get_bool("invert_y", false);
    g_cam.decouple_l_trigger = settings.get_bool("decouple_l_trigger", false);
    g_cam.zoom_scale =
        (g_cam.test_zoom > 0.1f) ? g_cam.test_zoom : parse_camera_zoom(settings.get("camera_zoom", "default"));
    g_outline.thickness =
        (g_outline.test_override > 0) ? g_outline.test_override
                                      : std::clamp(settings.get_int("outline_thickness", 1), 1, 3);

    if (g_cam.cutscene_cooldown > 0u)
        --g_cam.cutscene_cooldown;
    if (g_cam.active_ttl > 0u) {
        --g_cam.active_ttl;
        if (g_cam.active_ttl == 0u) {
            g_cam.yaw_offset_rad = 0.0f;
            g_cam.pitch_offset_rad = 0.0f;
        }
    }
    sync_mouse_to_stick(g_cam.enabled && g_cam.active_ttl > 0u);

    if (g_cam.debug_log && (g_cam.vblank_counter % 60u) == 0u) {
        const std::uint32_t qte_val = is_graffiti_qte_active(sys.memory) ? 1u : 0u;
        std::fprintf(stderr,
                     "[jgr-dbg] vb=%u pr=0x%08X act=%u yaw=%.1f pitch=%.1f zoom=%.2f "
                     "orbit=%u out_t=%d out_h=%u qte=%u ax=%.4f\n",
                     g_cam.vblank_counter, g_cam.last_cam_pr,
                     g_cam.active_ttl > 0u ? 1u : 0u,
                     (g_cam.yaw_offset_rad + g_cam.test_yaw_rad) / kDegToRad,
                     (g_cam.pitch_offset_rad + g_cam.test_pitch_rad) / kDegToRad,
                     g_cam.zoom_scale, g_cam.orbit_hits,
                     g_outline.thickness, g_outline.outline_hits, qte_val, g_ax_scale);
    }
}

dream::render::DeviceBindings jgr_wasd_mouse_preset() {
    using dream::render::BindSource;
    using dream::render::Binding;
    using dream::render::PadControl;

    dream::render::DeviceBindings d;
    auto key = [](const char* name) { return Binding{BindSource::Key, name, 1}; };
    auto mouse = [](const char* name) { return Binding{BindSource::MouseButton, name, 1}; };

    d[PadControl::StickUp] = key("W");
    d.slot(PadControl::StickUp, 1) = key("Up");
    d[PadControl::StickDown] = key("S");
    d.slot(PadControl::StickDown, 1) = key("Down");
    d[PadControl::StickLeft] = key("A");
    d.slot(PadControl::StickLeft, 1) = key("Left");
    d[PadControl::StickRight] = key("D");
    d.slot(PadControl::StickRight, 1) = key("Right");

    d[PadControl::Up] = key("Up");
    d[PadControl::Down] = key("Down");
    d[PadControl::Left] = key("Left");
    d[PadControl::Right] = key("Right");

    // Conflict-free Dreamcast JGR layout: A jump (Space), B dash (Left Shift),
    // L spray/recenter (Q), R camera/spray (E), Start (Return), X/Y mouse buttons.
    d[PadControl::A] = key("Space");
    d[PadControl::B] = key("Left Shift");
    d[PadControl::X] = mouse("left");
    d[PadControl::Y] = mouse("right");
    d[PadControl::LeftTrigger] = key("Q");
    d[PadControl::RightTrigger] = key("E");
    d[PadControl::Start] = key("Return");
    return d;
}

const dreamcomp::PortInfo kInfo = [] {
    dreamcomp::PortInfo p;
    p.id = "jgr";
    p.title = "Jet Grind Radio";
    p.players = 1;
    p.show_mods = false;
    p.independent_aim = true;
    p.vertical_camera_option = true;
    p.camera_zoom = true;
    p.outline_thickness_option = true;
    p.default_fps = "60";  // native 30 FPS gameplay; 60 = paced native, no forced interpolation
    p.wasd_mouse_preset = &jgr_wasd_mouse_preset;

    p.widescreen = &apply_widescreen;
    p.widescreen_anamorphic = true;
    p.max_aspect = kMaxAspect;

    // Measured Stage 1 ta_stage1 HUD rule; allow_edges=true lets Graphics tab pin HUD to 16:9/21:9 edges.
    p.hud.enabled = true;
    p.hud.min_shared = 2;
    p.hud.overlay_z = 0.5f;
    p.hud.full_width = 600.0f;
    p.hud.polygons = true;
    p.hud.polygon_min_z = 0.5f;
    p.hud.packed_polygons_only = false;
    p.hud.backdrop_cover = 0.6f;
    p.hud.allow_edges = true;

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

// --- Hor+ Widescreen & Free-Orbit Camera ---
// njSetCamera (0x8C27A7C8) computes dist = (w / _nj_aspect_x_) / (2 * tan(ang / 2)).
// Restore ax=1.0f on entry so dist stays at the 4:3 value (preserves vertical FOV),
// then set ax=(4/3)/A on exit so horizontal projection and frustum culling widen cleanly.
DC_HOOK_ENTRY(nj_set_camera) {
    const std::uint32_t pr = c.pr;
    g_cam.last_cam_pr = pr;
    record_cam_caller(pr);

    // Guard _nj_aspect_x_ against VBlank IRQ re-entrancy inside njSetCamera (0x8C27A7C8)
    // and its callee 0x8C2787A8 before 0x0C27A9D0 reads _nj_aspect_x_.
    ++g_nj_set_camera_depth;
    if (g_widescreen_active) {
        dreamcomp::write_f32(m, kNjAspectXAddr, 1.0f);
        dreamcomp::write_f32(m, kNjAspectYAddr, 1.0f);
    }

    // If kCallerSceneCam runs after kCallerGameplayCam already orbited this vblank,
    // 0x8C2E9930 already holds this frame's orbited camera — do not restore or double-rotate.
    if (pr == kCallerSceneCam && g_cam.orbited_vb == g_cam.vblank_counter)
        return false;

    const bool qte_active = is_graffiti_qte_active(m);
    const bool playable = is_playable_stage_active(m);
    const bool is_gameplay_cam = (pr == kCallerGameplayCam || pr == kCallerSceneCam);
    if (!is_gameplay_cam && !g_in_overlay) {
        g_cam.cutscene_cooldown = 16u;
        g_cam.active_ttl = 0u;
    } else if (!playable) {
        g_cam.active_ttl = 0u;
    }
    if ((is_gameplay_cam && g_cam.orbited_vb != g_cam.vblank_counter) ||
        (g_cam.has_saved_cam && c.r[4] == g_cam.saved_cam_ptr)) {
        restore_saved_cam(m);
    }

    // Only apply free-orbit / zoom on primary gameplay/scene camera callers (0x0C020592, 0x0C0B39BE)
    // while playable stage HUD tasks (34/86) are active; auto-yield on intro, tutorial demo videos,
    // fixed-FOV cameras, cutscene cuts, and graffiti QTEs.
    if (g_cam.enabled && is_gameplay_cam && playable && !g_in_overlay && !qte_active &&
        g_cam.cutscene_cooldown == 0u) {
        const bool was_active = (g_cam.active_ttl > 0u);
        g_cam.active_ttl = 4u;
        consume_aim_for_tick(was_active);

        const float yaw = g_cam.yaw_offset_rad + g_cam.test_yaw_rad;
        const float pitch = g_cam.pitch_offset_rad + g_cam.test_pitch_rad;
        const float zoom = g_cam.zoom_scale;

        if (std::fabs(yaw) > 0.001f || std::fabs(pitch) > 0.001f || std::fabs(zoom - 1.0f) > 0.01f) {
            const std::uint32_t cam = c.r[4];
            if (is_valid_ram_ptr(cam)) {
                const float px = dreamcomp::read_f32(m, cam + 0x00u);
                const float py = dreamcomp::read_f32(m, cam + 0x04u);
                const float pz = dreamcomp::read_f32(m, cam + 0x08u);
                const float vx = dreamcomp::read_f32(m, cam + 0x0Cu);
                const float vy = dreamcomp::read_f32(m, cam + 0x10u);
                const float vz = dreamcomp::read_f32(m, cam + 0x14u);
                const float vlen = std::sqrt(vx * vx + vy * vy + vz * vz);
                if (vlen > 1e-4f) {
                    g_cam.has_saved_cam = true;
                    g_cam.saved_cam_ptr = cam;
                    g_cam.saved_pos[0] = px; g_cam.saved_pos[1] = py; g_cam.saved_pos[2] = pz;
                    g_cam.saved_dir[0] = vx; g_cam.saved_dir[1] = vy; g_cam.saved_dir[2] = vz;

                    const float nx = vx / vlen;
                    const float ny = vy / vlen;
                    const float nz = vz / vlen;

                    // Approximate skater focus point along view direction.
                    const float fx = px + nx * g_cam.focus_dist;
                    const float fy = py + ny * g_cam.focus_dist;
                    const float fz = pz + nz * g_cam.focus_dist;

                    // Rotate normalized direction around world Y by yaw, then adjust pitch.
                    const float cy = std::cos(yaw);
                    const float sy = std::sin(yaw);
                    const float rx = nx * cy + nz * sy;
                    const float rz = -nx * sy + nz * cy;
                    const float horiz = std::sqrt(rx * rx + rz * rz);
                    const float base_pitch = std::atan2(ny, horiz);
                    const float new_pitch = std::clamp(base_pitch + pitch, -1.25f, 1.25f);
                    const float cp = std::cos(new_pitch);
                    const float sp = std::sin(new_pitch);
                    const float hscale = (horiz > 1e-4f) ? (cp / horiz) : 1.0f;

                    const float ndx = rx * hscale;
                    const float ndy = sp;
                    const float ndz = rz * hscale;
                    const float dist = g_cam.focus_dist * zoom;

                    dreamcomp::write_f32(m, cam + 0x00u, fx - ndx * dist);
                    dreamcomp::write_f32(m, cam + 0x04u, fy - ndy * dist);
                    dreamcomp::write_f32(m, cam + 0x08u, fz - ndz * dist);
                    dreamcomp::write_f32(m, cam + 0x0Cu, ndx * vlen);
                    dreamcomp::write_f32(m, cam + 0x10u, ndy * vlen);
                    dreamcomp::write_f32(m, cam + 0x14u, ndz * vlen);
                    g_cam.orbited_vb = g_cam.vblank_counter;
                    ++g_cam.orbit_hits;
                }
            }
        }
    }
    return false;
}

DC_HOOK_EXIT(nj_set_camera) {
    // Do NOT restore_saved_cam(m) here: 0x8C020592 copies the orbited NJS_CAMERA from r4
    // into global 0x8C2E9930 right after njSetCamera returns so all 29 stage building cullers
    // match the orbited view. on_port_vblank() restores stock state unconditionally next tick.
    if (g_nj_set_camera_depth > 0)
        --g_nj_set_camera_depth;
    if (g_nj_set_camera_depth == 0 && g_widescreen_active) {
        dreamcomp::write_f32(m, kNjAspectXAddr, g_ax_scale);
        dreamcomp::write_f32(m, kNjAspectYAddr, 1.0f);
    }
}

DC_HOOK_ENTRY(nj_set_aspect) {
    if (g_widescreen_active && g_nj_set_camera_depth == 0) {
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

// --- Camera-relative skating (rotate stick by active yaw offset) ---
DC_HOOK_EXIT(input_poll) {
    if (!g_cam.enabled || g_cam.active_ttl == 0u)
        return;

    // Auto-yield stick rotation during graffiti QTE flicks so inputs stay axis-aligned.
    if (is_graffiti_qte_active(m))
        return;

    // Optional decoupled L-trigger (#45): false (Classic) lets L recenter free-orbit yaw;
    // true (Decoupled) keeps your free-orbit angle intact while spraying.
    if (!g_cam.decouple_l_trigger) {
        const std::uint32_t press = m.read32(kInputBtnsAddr + 0x04u);
        if ((press & kBtnL) != 0u && std::fabs(g_cam.yaw_offset_rad) > 0.05f) {
            g_cam.yaw_offset_rad = 0.0f;
            g_cam.pitch_offset_rad = 0.0f;
        }
    }

    std::int32_t x1 = static_cast<std::int32_t>(m.read32(kInputStickAddr + 0x08u));
    std::int32_t y1 = static_cast<std::int32_t>(m.read32(kInputStickAddr + 0x0Cu));
    if (g_cam.has_test_stick) {
        x1 = g_cam.test_stick_x;
        y1 = g_cam.test_stick_y;
        const float mag = std::min(1.0f, std::sqrt(static_cast<float>(x1 * x1 + y1 * y1)) / 127.0f);
        dreamcomp::write_f32(m, kInputStickAddr + 0x04u, mag);
        m.write32(kInputStickAddr + 0x08u, static_cast<std::uint32_t>(x1));
        m.write32(kInputStickAddr + 0x0Cu, static_cast<std::uint32_t>(y1));
        const float angle_rad = std::atan2(static_cast<float>(x1), static_cast<float>(-y1));
        m.write32(kInputStickAddr + 0x00u, static_cast<std::uint32_t>(static_cast<std::int32_t>(angle_rad * kRadToBams)));
    }
    if (x1 == 0 && y1 == 0)
        return;

    const float yaw = g_cam.yaw_offset_rad + g_cam.test_yaw_rad;
    if (std::fabs(yaw) <= 0.005f)
        return;

    const float cy = std::cos(yaw);
    const float sy = std::sin(yaw);
    const float rx = static_cast<float>(x1) * cy - static_cast<float>(y1) * sy;
    const float ry = static_cast<float>(x1) * sy + static_cast<float>(y1) * cy;
    const std::int32_t nx = std::clamp(static_cast<std::int32_t>(std::lround(rx)), -128, 127);
    const std::int32_t ny = std::clamp(static_cast<std::int32_t>(std::lround(ry)), -128, 127);
    m.write32(kInputStickAddr + 0x08u, static_cast<std::uint32_t>(nx));
    m.write32(kInputStickAddr + 0x0Cu, static_cast<std::uint32_t>(ny));
    const float angle_rad = std::atan2(static_cast<float>(nx), static_cast<float>(-ny));
    m.write32(kInputStickAddr + 0x00u, static_cast<std::uint32_t>(static_cast<std::int32_t>(angle_rad * kRadToBams)));
}

// --- Cel-outline thickness (1x / 2x / 3x) with exact half-split -N extrusion (#43) ---
// Every character stores body + outline in the SAME NJD_CV_VN chunk as half-split pairs
// (k, k + n/2) with dot(n[k], n[k + n/2]) < -0.9f and inward-pointing outline normals (-N).
// Only v[k + n/2] is pushed OUTWARD along -n[k + n/2] by (scale - 1) * 0.095f; body stays untouched.
DC_HOOK_ENTRY(toon_draw_model) {
    return false;
}

DC_HOOK_EXIT(toon_draw_model) {
    restore_outline_vertices(m);
}

DC_HOOK_ENTRY(toon_xform_vn) {
    if (g_outline.thickness <= 1)
        return false;
    const std::uint32_t ctx = c.r[4];
    if (!is_valid_ram_ptr(ctx))
        return false;
    const std::uint32_t count = m.read32(ctx + 0x14u);
    const std::uint32_t src = m.read32(ctx + 0x18u);
    if (count < 2u || (count & 1u) != 0u || count > 8192u || !is_valid_ram_ptr(src))
        return false;

    restore_outline_vertices(m);
    const std::uint32_t half = count / 2u;
    const float eps = static_cast<float>(g_outline.thickness - 1) * g_outline.step;

    g_outline.saved_src_ptr = src;
    for (std::uint32_t k = 0; k < half; ++k) {
        const std::uint32_t ob = src + k * 24u;
        const std::uint32_t oo = src + (k + half) * 24u;
        const float bnx = dreamcomp::read_f32(m, ob + 0x0Cu);
        const float bny = dreamcomp::read_f32(m, ob + 0x10u);
        const float bnz = dreamcomp::read_f32(m, ob + 0x14u);
        const float onx = dreamcomp::read_f32(m, oo + 0x0Cu);
        const float ony = dreamcomp::read_f32(m, oo + 0x10u);
        const float onz = dreamcomp::read_f32(m, oo + 0x14u);
        const float dot = bnx * onx + bny * ony + bnz * onz;
        if (dot >= -0.9f)
            continue;

        const float px = dreamcomp::read_f32(m, oo + 0x00u);
        const float py = dreamcomp::read_f32(m, oo + 0x04u);
        const float pz = dreamcomp::read_f32(m, oo + 0x08u);
        g_outline.saved_indices.push_back(k + half);
        g_outline.saved_pos.push_back(px);
        g_outline.saved_pos.push_back(py);
        g_outline.saved_pos.push_back(pz);

        // Outline normals point INWARD (-N), so subtract onx/ony/onz to expand OUTWARD!
        dreamcomp::write_f32(m, oo + 0x00u, px - onx * eps);
        dreamcomp::write_f32(m, oo + 0x04u, py - ony * eps);
        dreamcomp::write_f32(m, oo + 0x08u, pz - onz * eps);
    }
    if (!g_outline.saved_indices.empty())
        ++g_outline.outline_hits;
    return false;
}

// --- Remaining lightweight pass-through hooks ---
DC_HOOK_ENTRY(pack_player_btns) { return false; }
DC_HOOK_EXIT(pack_player_btns) {}
DC_HOOK_ENTRY(scene_render) { return false; }
DC_HOOK_ENTRY(cam_apply_global) { return false; }
DC_HOOK_ENTRY(scene_cam_apply) { return false; }
DC_HOOK_ENTRY(modvol_shadow_set) { return false; }
DC_HOOK_ENTRY(toon_set_light) { return false; }

// --- Jet.net offline fail-out (never jump into un-recompiled /sg_dpldr.bin) ---
DC_HOOK_ENTRY(jetnet_launch) {
    if (!g_jetnet_warned) {
        g_jetnet_warned = true;
        std::fprintf(stderr, "[jgr] Jet.net online is disabled in this native port.\n");
    }
    c.r[0] = 0u;
    return true;
}

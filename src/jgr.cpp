// Jet Grind Radio (USA, MK-51058 V1.005): port registration.
// Verified addresses and RE notes: docs/GAME-INTERNALS.md, docs/findings/.
#include <cstdint>

#include "dream/runtime/system.h"
#include "dreamcomp/hook.h"
#include "dreamcomp/port.h"
#include "dreamcomp/settings.h"

namespace {

void on_port_start(dream::System& /*sys*/, dreamcomp::Settings& /*settings*/) {}
void on_port_vblank(dream::System& /*sys*/, dreamcomp::Settings& /*settings*/) {}

const dreamcomp::PortInfo kInfo = [] {
    dreamcomp::PortInfo p;
    p.id = "jgr";
    p.title = "Jet Grind Radio";
    p.players = 1;
    p.show_mods = false;
    p.default_fps = "60";  // native 30 FPS gameplay; 60 = paced native, no forced interpolation
    p.on_start = &on_port_start;
    p.on_vblank = &on_port_vblank;
    return p;
}();

dreamcomp::RegisterPort g_register(kInfo);

}  // namespace

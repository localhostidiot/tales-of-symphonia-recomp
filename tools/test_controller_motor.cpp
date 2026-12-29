// SPDX-License-Identifier: GPL-3.0-only
// Synthetic SDL2 virtual-controller verification of Starlet's host motor path.
#include "starlet/host/controllers.hpp"
#include <SDL.h>
#include <cstdio>
#include <vector>
int main() {
#if SDL_VERSION_ATLEAST(2, 24, 0)
    using starlet::host::Controllers;
    SDL_version ver{};
    SDL_GetVersion(&ver);
    if (ver.patch >= 50) { std::puts("controller motor: skipped (SDL2 compat)"); return 77; }
    std::vector<unsigned> changes;
    SDL_VirtualJoystickDesc desc{};
    desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    desc.naxes = 6;
    desc.nbuttons = 15;
    desc.userdata = &changes;
    desc.Rumble = [](void* p,Uint16 low,Uint16 high) {
        static_cast<std::vector<unsigned>*>(p)->push_back(unsigned(low)<<16|high);
        return 0;
    };
    Controllers pads;
    const int index = SDL_JoystickAttachVirtualEx(&desc);
    if (index < 0 || !SDL_IsGameController(index)) return 2;
    pads.update(); pads.motor(0,true);
    if (!changes.empty()) return 1;
    pads.update(); pads.update();
    if (changes != std::vector<unsigned>{0xFFFFFFFF}) return 1;
    pads.motor(0,false); pads.motor(1,true); pads.update();
    if (changes != std::vector<unsigned>{0xFFFFFFFF,0}) return 1;
    SDL_JoystickDetachVirtual(index); pads.update(); pads.motor(0,true); pads.update();
    std::puts("SDL controller motor: ok");
    return 0;
#else
    std::puts("controller motor: skipped (SDL2 >=2.24 required)"); return 77;
#endif
}

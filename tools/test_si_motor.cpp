// SPDX-License-Identifier: GPL-3.0-only
// Synthetic GameCube SI register checks, based on Gekko Recomp 050000e.
#include "gcrt/devices.hpp"
#include "gcrt/io.hpp"
#include "gcrt/runtime.hpp"
#include <cstdio>
#include <utility>
#include <vector>
int main() {
    if (!gcrt::memory_init()) return 2;
    gcrt::io_init();
    gcrt::PadState pad;
    pad.connected = true;
    std::vector<std::pair<int,bool>> motor;
    gcrt::si_init([&](int){ return pad; },[&](int port,bool on){motor.emplace_back(port,on);});
    auto cmd=[](unsigned port,std::uint32_t word){ gcrt::write32(0xCC006400u+port*12,word); };
    auto send=[] { gcrt::write32(0xCC006438u,0x80000000u); };
    cmd(0,0x00400301u);
    gcrt::write32(0xCC006438u,0x0F0F0F0Fu);
    if (!motor.empty()) return 1;
    send(); send();
    cmd(0,0x00400303u); // reserved
    cmd(2,0x00400301u); send(); send();
    cmd(0,0x00400302u);
    cmd(2,0x00400300u); send();
    if (motor != std::vector<std::pair<int,bool>>{{0,true},{2,true},{0,false},{2,false}}) return 1;
    std::puts("SI motor: ok");
    return 0;
}

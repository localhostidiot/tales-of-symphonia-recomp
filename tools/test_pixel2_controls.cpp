// Game-free control regression. Compile against the pinned Starlet pad.cpp.
#include "tos-pixel2-controls.hpp"
#include <cassert>
#include <cstdio>
using namespace starlet::host;
using gcrt::tos_port::apply_pixel2;
GameCubePad convert(Gamepad raw) {
    raw.connected=true;
    GameCubeMapping m;
    m.up=bit(Input::dpad_up); m.down=bit(Input::dpad_down);
    m.left=bit(Input::dpad_left); m.right=bit(Input::dpad_right);
    m.trigger_threshold=16000;
    m.main_stick={StickResponse::Shape::axial,3932,false,32768.f,false,100};
    apply_pixel2(raw,m);
    return to_gamecube(raw,m);
}
int main() {
    Gamepad raw;
    raw.buttons=bit(Input::south)|bit(Input::east)|bit(Input::west)|bit(Input::north);
    assert(convert(raw).buttons == (pad_button::a|pad_button::b|pad_button::x|pad_button::y));
    raw={}; raw.buttons=bit(Input::right_shoulder)|bit(Input::left_shoulder);
    auto out=convert(raw);
    assert(out.buttons==(pad_button::r|pad_button::l) && out.trigger_left==255 && out.trigger_right==255);
    raw={}; raw.right_trigger=17000;
    assert(convert(raw).buttons==pad_button::z);
    raw={}; raw.buttons=bit(Input::dpad_up); raw.left_y=-32767;
    out=convert(raw); assert(out.stick_y>90 && !(out.buttons&pad_button::up));
    raw.left_trigger=17000; out=convert(raw);
    assert(out.stick_y==0 && out.buttons==pad_button::up && out.trigger_left==0);
    std::puts("Pixel 2 controls: label, shoulder, Z and L2 shift tests passed");
}

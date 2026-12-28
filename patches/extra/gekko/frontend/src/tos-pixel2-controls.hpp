#pragma once
#include "starlet/host/pad.hpp"
namespace gcrt::tos_port {
inline void apply_pixel2(starlet::host::Gamepad& raw,starlet::host::GameCubeMapping& device_layout){
            using starlet::host::Input;
            using starlet::host::bit;
            // ZyperOS maps these gamepad names to the physical A/B/X/Y labels in order.
            device_layout.a = bit(Input::south);
            device_layout.b = bit(Input::east);
            device_layout.x = bit(Input::west);
            device_layout.y = bit(Input::north);
            device_layout.z = bit(Input::right_trigger);
            device_layout.l = bit(Input::left_shoulder);
            device_layout.r = bit(Input::right_shoulder);
            device_layout.trigger_left = {false, true};
            device_layout.trigger_right = {false, true};
            // L2 alone is exclusively a mode shift, not GameCube L.
            const bool digital = raw.left_trigger > 16000;
            if (digital) {
                raw.left_x = raw.left_y = 0;
            } else {
                const auto dirs = bit(Input::dpad_up) | bit(Input::dpad_down) |
                                  bit(Input::dpad_left) | bit(Input::dpad_right);
                raw.buttons &= ~dirs;
            }
}
}

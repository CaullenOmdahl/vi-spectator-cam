#pragma once

#include "config.hpp"
#include "math.hpp"

#include <algorithm>
#include <cstdint>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace spectator {

struct SampledControls {
    bool toggle_pressed = false;
    bool speed_up_pressed = false;
    bool speed_down_pressed = false;
    FlightInput flight{};
};

class InputSampler {
public:
    InputSampler() noexcept = default;

    void reset() noexcept
    {
        have_prev_mouse_ = false;
    }

    SampledControls sample(const Config& cfg, bool active, float dt) noexcept
    {
        SampledControls out{};
#ifdef _WIN32
        const bool toggle_down = is_key_down(static_cast<int>(cfg.toggle_vk));
        bool pad_toggle_down = false;

        XInputState pad{};
        const bool has_pad = poll_xinput(pad);
        if (has_pad) {
            constexpr uint16_t kCombo = kPadLb | kPadRb | kPadRThumb;
            pad_toggle_down = (pad.buttons & kCombo) == kCombo;
        }

        const bool any_toggle = toggle_down || pad_toggle_down;
        out.toggle_pressed = any_toggle && !prev_toggle_down_;
        prev_toggle_down_ = any_toggle;

        if (!active) {
            have_prev_mouse_ = false;
            prev_speed_up_ = false;
            prev_speed_down_ = false;
            return out;
        }

        // Speed step keys: ] / [ or DPad Up / Down
        const bool up_down = is_key_down(VK_OEM_6) || is_key_down(VK_ADD) ||
                             (has_pad && (pad.buttons & kPadDpadUp) != 0);
        const bool dn_down = is_key_down(VK_OEM_4) || is_key_down(VK_SUBTRACT) ||
                             (has_pad && (pad.buttons & kPadDpadDown) != 0);
        out.speed_up_pressed = up_down && !prev_speed_up_;
        out.speed_down_pressed = dn_down && !prev_speed_down_;
        prev_speed_up_ = up_down;
        prev_speed_down_ = dn_down;

        // Keyboard flight
        if (is_key_down('W')) out.flight.forward += 1.0f;
        if (is_key_down('S')) out.flight.forward -= 1.0f;
        if (is_key_down('D')) out.flight.right   += 1.0f;
        if (is_key_down('A')) out.flight.right   -= 1.0f;
        if (is_key_down('E') || is_key_down(VK_SPACE))   out.flight.up += 1.0f;
        if (is_key_down('Q') || is_key_down(VK_CONTROL)) out.flight.up -= 1.0f;

        out.flight.boost = is_key_down(VK_SHIFT) || (has_pad && (pad.buttons & kPadRb) != 0);
        out.flight.slow  = is_key_down(VK_MENU)  || (has_pad && (pad.buttons & kPadLb) != 0);

        // Mouse look
        const bool look_allowed = !cfg.require_rmb_to_look || is_key_down(VK_RBUTTON);
        POINT pt{};
        if (look_allowed && GetCursorPos(&pt)) {
            if (have_prev_mouse_) {
                const float dx = static_cast<float>(pt.x - prev_mouse_.x);
                const float dy = static_cast<float>(pt.y - prev_mouse_.y);
                const float y_sign = cfg.invert_y ? 1.0f : -1.0f;
                out.flight.yaw_delta_rad   -= dx * cfg.mouse_sensitivity;
                out.flight.pitch_delta_rad += dy * cfg.mouse_sensitivity * y_sign;
            }
            prev_mouse_ = pt;
            have_prev_mouse_ = true;
        } else {
            have_prev_mouse_ = false;
        }

        // Gamepad flight + look
        if (has_pad) {
            const float lx = apply_deadzone(static_cast<float>(pad.lx) / 32767.0f, cfg.stick_deadzone);
            const float ly = apply_deadzone(static_cast<float>(pad.ly) / 32767.0f, cfg.stick_deadzone);
            const float rx = apply_deadzone(static_cast<float>(pad.rx) / 32767.0f, cfg.stick_deadzone);
            const float ry = apply_deadzone(static_cast<float>(pad.ry) / 32767.0f, cfg.stick_deadzone);
            const float lt = static_cast<float>(pad.lt) / 255.0f;
            const float rt = static_cast<float>(pad.rt) / 255.0f;

            out.flight.forward += ly;
            out.flight.right   += lx;
            out.flight.up      += (rt - lt);

            const float y_sign = cfg.invert_y ? -1.0f : 1.0f;
            out.flight.yaw_delta_rad   -= rx * cfg.stick_sensitivity * dt;
            out.flight.pitch_delta_rad += ry * cfg.stick_sensitivity * dt * y_sign;
        }

        out.flight.forward = std::clamp(out.flight.forward, -1.0f, 1.0f);
        out.flight.right   = std::clamp(out.flight.right,   -1.0f, 1.0f);
        out.flight.up      = std::clamp(out.flight.up,      -1.0f, 1.0f);
#else
        (void)cfg;
        (void)active;
        (void)dt;
#endif
        return out;
    }

private:
#ifdef _WIN32
    static constexpr uint16_t kPadDpadUp   = 0x0001u;
    static constexpr uint16_t kPadDpadDown = 0x0002u;
    static constexpr uint16_t kPadRThumb   = 0x0080u;
    static constexpr uint16_t kPadLb       = 0x0100u;
    static constexpr uint16_t kPadRb       = 0x0200u;

    struct XInputState {
        uint16_t buttons = 0;
        uint8_t lt = 0;
        uint8_t rt = 0;
        int16_t lx = 0;
        int16_t ly = 0;
        int16_t rx = 0;
        int16_t ry = 0;
    };

    struct RawXInputGamepad {
        uint16_t wButtons;
        uint8_t  bLeftTrigger;
        uint8_t  bRightTrigger;
        int16_t  sThumbLX;
        int16_t  sThumbLY;
        int16_t  sThumbRX;
        int16_t  sThumbRY;
    };

    struct RawXInputState {
        uint32_t dwPacketNumber;
        RawXInputGamepad Gamepad;
    };

    using XInputGetStateFn = uint32_t(WINAPI*)(uint32_t, RawXInputState*);

    static bool is_key_down(int vk) noexcept
    {
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }

    bool poll_xinput(XInputState& out) noexcept
    {
        if (!xinput_probed_) {
            xinput_probed_ = true;
            HMODULE mod = GetModuleHandleA("xinput1_4.dll");
            if (!mod) mod = GetModuleHandleA("xinput9_1_0.dll");
            if (!mod) mod = LoadLibraryA("xinput1_4.dll");
            if (!mod) mod = LoadLibraryA("xinput9_1_0.dll");
            if (mod) {
                xinput_get_state_ = reinterpret_cast<XInputGetStateFn>(
                    reinterpret_cast<void*>(GetProcAddress(mod, "XInputGetState")));
            }
        }
        if (!xinput_get_state_)
            return false;
        RawXInputState raw{};
        if (xinput_get_state_(0, &raw) != 0)
            return false;
        out.buttons = raw.Gamepad.wButtons;
        out.lt = raw.Gamepad.bLeftTrigger;
        out.rt = raw.Gamepad.bRightTrigger;
        out.lx = raw.Gamepad.sThumbLX;
        out.ly = raw.Gamepad.sThumbLY;
        out.rx = raw.Gamepad.sThumbRX;
        out.ry = raw.Gamepad.sThumbRY;
        return true;
    }

    XInputGetStateFn xinput_get_state_ = nullptr;
    bool xinput_probed_ = false;
    POINT prev_mouse_{};
    bool prev_toggle_down_ = false;
    bool prev_speed_up_ = false;
    bool prev_speed_down_ = false;
#endif
    bool have_prev_mouse_ = false;
};

} // namespace spectator

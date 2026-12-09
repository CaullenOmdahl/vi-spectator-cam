#include "config.hpp"
#include "math.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

namespace {

bool near(float a, float b, float eps = 1e-4f)
{
    return std::fabs(a - b) <= eps;
}

void test_basis_north_and_yaw()
{
    const auto north = spectator::basis_from_rot_rad(0.0f, 0.0f);
    assert(near(north.forward.x, 0.0f));
    assert(near(north.forward.y, 1.0f));
    assert(near(north.forward.z, 0.0f));
    assert(near(north.right.x, 1.0f));
    assert(near(north.right.y, 0.0f));

    // +90 deg yaw rotates North (+Y) counter-clockwise to West (-X)
    const auto west = spectator::basis_from_rot_rad(0.0f, spectator::kPi * 0.5f);
    assert(near(west.forward.x, -1.0f));
    assert(near(west.forward.y, 0.0f));
    assert(near(west.right.x, 0.0f));
    assert(near(west.right.y, 1.0f));

    // Pitch +45 deg tilts nose up (+Z)
    const auto up45 = spectator::basis_from_rot_rad(spectator::kPi * 0.25f, 0.0f);
    assert(near(up45.forward.z, std::sqrt(0.5f)));
    assert(near(up45.forward.y, std::sqrt(0.5f)));
}

void test_pitch_clamp_and_yaw_wrap()
{
    assert(near(spectator::clamp_pitch_rad(10.0f), spectator::kMaxPitchRad));
    assert(near(spectator::clamp_pitch_rad(-10.0f), -spectator::kMaxPitchRad));

    const float wrapped = spectator::wrap_yaw_rad(3.0f * spectator::kPi);
    assert(near(std::fabs(wrapped), spectator::kPi));
}

void test_deadzone()
{
    assert(near(spectator::apply_deadzone(0.10f, 0.14f), 0.0f));
    assert(near(spectator::apply_deadzone(-0.14f, 0.14f), 0.0f));
    assert(near(spectator::apply_deadzone(1.0f, 0.14f), 1.0f));
    assert(near(spectator::apply_deadzone(-1.0f, 0.14f), -1.0f));
}

void test_flight_integration()
{
    spectator::FlightState st{};
    st.speed = 20.0f;

    spectator::FlightInput in{};
    in.forward = 1.0f;
    in.boost = true;

    // Instant settle with high damping rate
    for (int i = 0; i < 60; ++i) {
        spectator::integrate_flight(st, in, 4.0f, 0.25f, 50.0f, 1.0f / 60.0f);
    }
    assert(near(st.vel.y, 80.0f, 0.5f));
    assert(st.pos.y > 75.0f && st.pos.y <= 80.0f);
    assert(near(st.pos.x, 0.0f, 1e-3f));

    // Decelerate back toward zero when input stops
    spectator::FlightInput idle{};
    for (int i = 0; i < 120; ++i) {
        spectator::integrate_flight(st, idle, 4.0f, 0.25f, 20.0f, 1.0f / 60.0f);
    }
    assert(near(st.vel.y, 0.0f, 1e-2f));
}

void test_config_parser()
{
    const char* ini =
        "# comment\n"
        "[spectator]\n"
        "toggle_vk = 0x77 ; F8\n"
        "base_speed = 42.5\n"
        "invert_y = true\n"
        "require_rmb_to_look = false\n"
        "update_streaming_focus = false\n"
        "freeze_player = 0\n";

    const auto cfg = spectator::parse_config_text(ini);
    assert(cfg.toggle_vk == 0x77u);
    assert(near(cfg.base_speed, 42.5f));
    assert(cfg.invert_y);
    assert(!cfg.require_rmb_to_look);
    assert(!cfg.update_streaming_focus);
    assert(!cfg.freeze_player);
}

} // namespace

int main()
{
    test_basis_north_and_yaw();
    test_pitch_clamp_and_yaw_wrap();
    test_deadzone();
    test_flight_integration();
    test_config_parser();
    std::cout << "vi-spectator-cam math & config tests passed\n";
    return 0;
}

#pragma once

#include <algorithm>
#include <cmath>

namespace spectator {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Basis {
    Vec3 forward{};
    Vec3 right{};
    Vec3 up{};
};

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kMaxPitchRad = 89.0f * (kPi / 180.0f);

inline Vec3 operator+(Vec3 a, Vec3 b) noexcept { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) noexcept { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) noexcept { return {a.x * s, a.y * s, a.z * s}; }

inline float clamp_pitch_rad(float pitch_rad) noexcept
{
    return std::clamp(pitch_rad, -kMaxPitchRad, kMaxPitchRad);
}

inline float wrap_yaw_rad(float yaw_rad) noexcept
{
    float y = std::fmod(yaw_rad + kPi, 2.0f * kPi);
    if (y < 0.0f)
        y += 2.0f * kPi;
    return y - kPi;
}

/*
 * RAGE Z-up camera basis for rotation order 2 (pitch X, roll Y, yaw Z in radians):
 *   yaw = 0 faces +Y (North), right = +X (East), world up = +Z.
 *   positive yaw rotates counter-clockwise toward -X (West).
 *   positive pitch tilts nose up toward +Z.
 */
inline Basis basis_from_rot_rad(float pitch_rad, float yaw_rad) noexcept
{
    const float cp = std::cos(pitch_rad);
    const float sp = std::sin(pitch_rad);
    const float cy = std::cos(yaw_rad);
    const float sy = std::sin(yaw_rad);

    Basis b{};
    b.forward = {-sy * cp, cy * cp, sp};
    b.right   = {cy, sy, 0.0f};
    b.up      = {0.0f, 0.0f, 1.0f};
    return b;
}

inline float apply_deadzone(float raw, float deadzone) noexcept
{
    const float a = std::fabs(raw);
    if (a <= deadzone)
        return 0.0f;
    const float scaled = (a - deadzone) / (1.0f - deadzone);
    return (raw < 0.0f) ? -scaled : scaled;
}

inline Vec3 damp_vec3(Vec3 current, Vec3 target, float rate, float dt) noexcept
{
    if (dt <= 0.0f || rate <= 0.0f)
        return target;
    const float alpha = 1.0f - std::exp(-rate * dt);
    return current + (target - current) * alpha;
}

struct FlightInput {
    float forward = 0.0f;  // [-1..1] W/S or Left Stick Y
    float right = 0.0f;    // [-1..1] D/A or Left Stick X
    float up = 0.0f;       // [-1..1] E/Q, Space/Ctrl, or RT/LT
    float yaw_delta_rad = 0.0f;
    float pitch_delta_rad = 0.0f;
    bool boost = false;
    bool slow = false;
};

struct FlightState {
    Vec3 pos{};
    Vec3 vel{};
    float pitch_rad = 0.0f;
    float yaw_rad = 0.0f;
    float roll_rad = 0.0f;
    float fov_deg = 60.0f;
    float speed = 18.0f;
};

inline void integrate_flight(FlightState& st, const FlightInput& in,
                             float boost_mult, float slow_mult,
                             float damping, float dt) noexcept
{
    if (dt <= 0.0f)
        return;
    const float clamped_dt = std::min(dt, 0.1f);

    st.yaw_rad = wrap_yaw_rad(st.yaw_rad + in.yaw_delta_rad);
    st.pitch_rad = clamp_pitch_rad(st.pitch_rad + in.pitch_delta_rad);

    const Basis b = basis_from_rot_rad(st.pitch_rad, st.yaw_rad);
    Vec3 wish = b.forward * in.forward + b.right * in.right + b.up * in.up;
    const float len_sq = wish.x * wish.x + wish.y * wish.y + wish.z * wish.z;
    if (len_sq > 1.0f) {
        const float inv = 1.0f / std::sqrt(len_sq);
        wish = wish * inv;
    }

    float mult = 1.0f;
    if (in.boost)
        mult *= boost_mult;
    if (in.slow)
        mult *= slow_mult;

    const Vec3 target_vel = wish * (st.speed * mult);
    st.vel = damp_vec3(st.vel, target_vel, damping, clamped_dt);
    st.pos = st.pos + st.vel * clamped_dt;
}

} // namespace spectator

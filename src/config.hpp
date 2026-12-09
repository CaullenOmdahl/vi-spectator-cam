#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace spectator {

struct Config {
    uint32_t toggle_vk = 0x76;        // VK_F7
    float base_speed = 18.0f;         // meters / second
    float min_speed = 1.0f;           // meters / second
    float max_speed = 250.0f;         // meters / second
    float boost_mult = 4.0f;          // Shift / RB hold multiplier
    float slow_mult = 0.25f;          // Alt / LB hold multiplier
    float mouse_sensitivity = 0.0028f;// radians per pixel
    float stick_sensitivity = 2.4f;   // radians per second at full deflection
    float stick_deadzone = 0.14f;     // normalized [0..1]
    float move_damping = 14.0f;       // exponential smoothing rate (higher = snappier)
    bool invert_y = false;
    bool require_rmb_to_look = true;  // hold RMB to look with mouse (prevents fighting cursor/menus)
    bool update_streaming_focus = true;
    bool freeze_player = true;
};

inline std::string trim_copy(std::string_view sv)
{
    size_t b = 0;
    while (b < sv.size() && std::isspace(static_cast<unsigned char>(sv[b])))
        ++b;
    size_t e = sv.size();
    while (e > b && std::isspace(static_cast<unsigned char>(sv[e - 1])))
        --e;
    return std::string(sv.substr(b, e - b));
}

inline bool parse_bool(std::string_view v, bool fallback) noexcept
{
    if (v == "1" || v == "true" || v == "TRUE" || v == "yes" || v == "on")
        return true;
    if (v == "0" || v == "false" || v == "FALSE" || v == "no" || v == "off")
        return false;
    return fallback;
}

inline float parse_float(const std::string& v, float fallback) noexcept
{
    char* end = nullptr;
    const float out = std::strtof(v.c_str(), &end);
    return (end && end != v.c_str()) ? out : fallback;
}

inline uint32_t parse_u32(const std::string& v, uint32_t fallback) noexcept
{
    char* end = nullptr;
    const unsigned long out = std::strtoul(v.c_str(), &end, 0);
    return (end && end != v.c_str()) ? static_cast<uint32_t>(out) : fallback;
}

inline Config parse_config_text(std::string_view text)
{
    Config cfg{};
    std::istringstream iss{std::string(text)};
    std::string line;
    while (std::getline(iss, line)) {
        const auto hash = line.find_first_of("#;");
        if (hash != std::string::npos)
            line.erase(hash);
        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = trim_copy(std::string_view(line).substr(0, eq));
        const std::string val = trim_copy(std::string_view(line).substr(eq + 1));
        if (key.empty() || val.empty())
            continue;

        if (key == "toggle_vk") {
            cfg.toggle_vk = parse_u32(val, cfg.toggle_vk);
        } else if (key == "base_speed") {
            cfg.base_speed = std::clamp(parse_float(val, cfg.base_speed), 0.5f, 500.0f);
        } else if (key == "min_speed") {
            cfg.min_speed = std::clamp(parse_float(val, cfg.min_speed), 0.1f, 100.0f);
        } else if (key == "max_speed") {
            cfg.max_speed = std::clamp(parse_float(val, cfg.max_speed), 5.0f, 2000.0f);
        } else if (key == "boost_mult") {
            cfg.boost_mult = std::clamp(parse_float(val, cfg.boost_mult), 1.0f, 25.0f);
        } else if (key == "slow_mult") {
            cfg.slow_mult = std::clamp(parse_float(val, cfg.slow_mult), 0.02f, 1.0f);
        } else if (key == "mouse_sensitivity") {
            cfg.mouse_sensitivity = std::clamp(parse_float(val, cfg.mouse_sensitivity), 0.0001f, 0.05f);
        } else if (key == "stick_sensitivity") {
            cfg.stick_sensitivity = std::clamp(parse_float(val, cfg.stick_sensitivity), 0.1f, 12.0f);
        } else if (key == "stick_deadzone") {
            cfg.stick_deadzone = std::clamp(parse_float(val, cfg.stick_deadzone), 0.0f, 0.5f);
        } else if (key == "move_damping") {
            cfg.move_damping = std::clamp(parse_float(val, cfg.move_damping), 1.0f, 60.0f);
        } else if (key == "invert_y") {
            cfg.invert_y = parse_bool(val, cfg.invert_y);
        } else if (key == "require_rmb_to_look") {
            cfg.require_rmb_to_look = parse_bool(val, cfg.require_rmb_to_look);
        } else if (key == "update_streaming_focus") {
            cfg.update_streaming_focus = parse_bool(val, cfg.update_streaming_focus);
        } else if (key == "freeze_player") {
            cfg.freeze_player = parse_bool(val, cfg.freeze_player);
        }
    }
    if (cfg.max_speed < cfg.min_speed)
        cfg.max_speed = cfg.min_speed;
    cfg.base_speed = std::clamp(cfg.base_speed, cfg.min_speed, cfg.max_speed);
    return cfg;
}

inline std::string default_config_text()
{
    return
        "; VI Spectator Cam configuration\n"
        "; Hotkey uses Win32 virtual-key codes (0x76 = F7, 0x77 = F8, 0x78 = F9).\n"
        "[spectator]\n"
        "toggle_vk = 0x76\n"
        "base_speed = 18.0\n"
        "min_speed = 1.0\n"
        "max_speed = 250.0\n"
        "boost_mult = 4.0\n"
        "slow_mult = 0.25\n"
        "mouse_sensitivity = 0.0028\n"
        "stick_sensitivity = 2.4\n"
        "stick_deadzone = 0.14\n"
        "move_damping = 14.0\n"
        "invert_y = false\n"
        "require_rmb_to_look = true\n"
        "update_streaming_focus = true\n"
        "freeze_player = true\n";
}

inline Config load_or_create_config(const std::string& path)
{
    std::ifstream in(path);
    if (in.is_open()) {
        std::ostringstream ss;
        ss << in.rdbuf();
        return parse_config_text(ss.str());
    }
    std::ofstream out(path);
    if (out.is_open()) {
        out << default_config_text();
    }
    return Config{};
}

} // namespace spectator

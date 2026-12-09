#include "config.hpp"
#include "input.hpp"
#include "math.hpp"
#include "menu_ext.hpp"

#include <vise.h>
#include <vise.hpp>
#include <vise_game.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace {

constexpr std::string_view kPluginName    = "vi-spectator-cam";
constexpr std::string_view kPluginVersion = "0.1.0";
constexpr std::string_view kPluginAuthor  = "CaullenOmdahl";

inline vise::Vec3 to_vise(spectator::Vec3 v) noexcept
{
    return {v.x, v.y, v.z};
}

inline spectator::Vec3 from_vise(vise::Vec3 v) noexcept
{
    return {v.x, v.y, v.z};
}

std::string resolve_config_path()
{
#ifdef _WIN32
    HMODULE self = nullptr;
    if (GetModuleHandleExA(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(&resolve_config_path),
            &self) &&
        self) {
        char buf[MAX_PATH]{};
        const DWORD n = GetModuleFileNameA(self, buf, static_cast<DWORD>(sizeof(buf)));
        if (n > 0 && n < sizeof(buf)) {
            std::string full(buf, n);
            const auto slash = full.find_last_of("\\/");
            const std::string dir = (slash == std::string::npos) ? "." : full.substr(0, slash);
            return dir + "\\vi-spectator-cam.ini";
        }
    }
#endif
    return "vi-spectator-cam.ini";
}

void log_msg(const vise_host_api_v1* host, vise_log_level_t level, std::string_view msg) noexcept
{
    if (host && host->log) {
        host->log(host->ctx, level, {msg.data(), msg.size()});
    }
}

class SpectatorPlugin {
public:
    bool init(const vise_host_api_v1* host)
    {
        host_ = host;
        cfg_ = spectator::load_or_create_config(resolve_config_path());
        flight_.speed = cfg_.base_speed;
        freecam_ = vise::game::Freecam(host_);

        if (host_->register_tick(host_->ctx, &SpectatorPlugin::on_tick, this, &tick_handle_) != VISE_OK ||
            !vise_handle_valid(tick_handle_)) {
            log_msg(host_, VISE_LOG_ERROR, "vi-spectator-cam: failed to register script tick");
            return false;
        }

        menu_.attach();
        log_msg(host_, VISE_LOG_INFO,
                "vi-spectator-cam initialized (toggle: F7 or LB+RB+R3, hold RMB/R-Stick to look)");
        return true;
    }

    void shutdown() noexcept
    {
        deactivate();
        menu_.detach();
        if (host_ && vise_handle_valid(tick_handle_)) {
            host_->unregister_tick(host_->ctx, tick_handle_);
            tick_handle_ = {};
        }
        host_ = nullptr;
    }

private:
    static void VISE_CALL on_tick(void* user, double dt_seconds)
    {
        if (auto* self = static_cast<SpectatorPlugin*>(user)) {
            self->tick(static_cast<float>(dt_seconds));
        }
    }

    void tick(float dt) noexcept
    {
        const auto menu_req = menu_.consume_pending();
        if (menu_req.speed_override > 0.0f) {
            flight_.speed = std::clamp(menu_req.speed_override, cfg_.min_speed, cfg_.max_speed);
        }

        const auto controls = sampler_.sample(cfg_, freecam_.active(), dt);

        if (menu_req.toggle_changed) {
            if (menu_req.desired_active && !freecam_.active()) {
                activate();
                return;
            }
            if (!menu_req.desired_active && freecam_.active()) {
                deactivate();
                return;
            }
        }

        if (controls.toggle_pressed) {
            if (freecam_.active()) {
                deactivate();
            } else {
                activate();
            }
            return;
        }

        if (!freecam_.active())
            return;

        if (menu_req.reset_to_player) {
            seed_from_player();
        }

        if (controls.speed_up_pressed) {
            flight_.speed = std::clamp(flight_.speed * 1.35f, cfg_.min_speed, cfg_.max_speed);
        } else if (controls.speed_down_pressed) {
            flight_.speed = std::clamp(flight_.speed / 1.35f, cfg_.min_speed, cfg_.max_speed);
        }

        spectator::integrate_flight(
            flight_,
            controls.flight,
            cfg_.boost_mult,
            cfg_.slow_mult,
            cfg_.move_damping,
            dt > 0.0f ? dt : (1.0f / 60.0f));

        (void)freecam_.update(
            to_vise(flight_.pos),
            {flight_.pitch_rad, flight_.roll_rad, flight_.yaw_rad},
            flight_.fov_deg,
            2);

        if (cfg_.update_streaming_focus) {
            vise::game::Streaming streaming(host_);
            (void)streaming.set_focus_pos_and_vel(to_vise(flight_.pos), to_vise(flight_.vel));
        }
    }

    void seed_from_player() noexcept
    {
        vise::game::Camera cam(host_);
        vise::Vec3 pos = cam.coords();
        const vise::Vec3 rot = cam.cam_rot_rad(2);
        const float fov = cam.fov();

        if (!vise::game::is_finite(pos) || (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f)) {
            const auto ped = vise::game::Player::local(host_).ped();
            if (ped.valid()) {
                pos = ped.coords();
                pos.z += 1.0f;
            }
        }

        flight_.pos = from_vise(pos);
        flight_.vel = {};
        flight_.pitch_rad = spectator::clamp_pitch_rad(rot.x);
        flight_.roll_rad = 0.0f;
        flight_.yaw_rad = spectator::wrap_yaw_rad(rot.z);
        flight_.fov_deg = (std::isfinite(fov) && fov > 10.0f && fov < 130.0f) ? fov : 60.0f;
    }

    void activate() noexcept
    {
        const auto ped = vise::game::Player::local(host_).ped();
        if (!ped.valid()) {
            log_msg(host_, VISE_LOG_WARN,
                    "vi-spectator-cam: local player ped unavailable yet; ignoring toggle");
            menu_.sync_active(false);
            return;
        }

        seed_from_player();
        sampler_.reset();

        if (!freecam_.begin(
                to_vise(flight_.pos),
                {flight_.pitch_rad, flight_.roll_rad, flight_.yaw_rad},
                flight_.fov_deg,
                vise::game::Camera::kCamDefaultAnimated,
                2)) {
            log_msg(host_, VISE_LOG_ERROR, "vi-spectator-cam: failed to activate Freecam");
            menu_.sync_active(false);
            return;
        }

        if (cfg_.freeze_player) {
            frozen_ped_ = ped.handle();
            (void)ped.freeze_entity_position(true);
        }

        menu_.sync_active(true);

        char buf[128]{};
        std::snprintf(buf, sizeof(buf),
                      "vi-spectator-cam: active at (%.1f, %.1f, %.1f), speed %.1f m/s",
                      flight_.pos.x, flight_.pos.y, flight_.pos.z, flight_.speed);
        log_msg(host_, VISE_LOG_INFO, buf);
    }

    void deactivate() noexcept
    {
        if (freecam_.active()) {
            (void)freecam_.end(false, 0);
            if (cfg_.update_streaming_focus) {
                vise::game::Streaming streaming(host_);
                (void)streaming.clear_focus();
            }
            log_msg(host_, VISE_LOG_INFO, "vi-spectator-cam: deactivated");
        }
        if (frozen_ped_.valid()) {
            vise::game::Entity(host_, frozen_ped_).freeze_entity_position(false);
            frozen_ped_ = {};
        }
        sampler_.reset();
        menu_.sync_active(false);
    }

    const vise_host_api_v1* host_ = nullptr;
    vise_handle_t tick_handle_{};
    spectator::Config cfg_{};
    spectator::FlightState flight_{};
    spectator::InputSampler sampler_{};
    spectator::MenuBridge menu_{};
    vise::game::Freecam freecam_{};
    vise::NativeHandle frozen_ped_{};
};

SpectatorPlugin g_plugin;

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    if (!vise_host_compatible(host))
        return VISE_ERR_ABI_MISMATCH;
    if (!info)
        return VISE_ERR_INVALID_ARG;

    if (vise::fill_info(info, kPluginName, kPluginVersion, kPluginAuthor) != VISE_OK)
        return VISE_ERR_INVALID_ARG;

    return g_plugin.init(host) ? VISE_OK : VISE_ERR_INTERNAL;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* /*host*/)
{
    g_plugin.shutdown();
}

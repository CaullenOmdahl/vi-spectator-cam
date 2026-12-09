#pragma once

#include <vise.h>

#include <atomic>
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

#ifdef __cplusplus
extern "C" {
#endif

#define VISE_MENU_EXT_ABI_MAJOR 1
#define VISE_MENU_EXT_ABI_MINOR 0

typedef uint64_t vise_menu_ext_handle_t;
typedef void (VISE_CALL *vise_menu_action_fn)(void* user);
typedef void (VISE_CALL *vise_menu_toggle_fn)(void* user, int32_t enabled);

typedef struct vise_menu_ext_v1 {
    uint32_t size;
    uint16_t abi_major;
    uint16_t abi_minor;

    vise_status_t (VISE_CALL *register_submenu)(
        const char* page_id,
        const char* title,
        const char* description,
        vise_menu_ext_handle_t* out_handle);

    vise_status_t (VISE_CALL *unregister_submenu)(
        vise_menu_ext_handle_t handle);

    vise_status_t (VISE_CALL *register_action)(
        const char* page_id,
        const char* label,
        const char* description,
        vise_menu_action_fn fn,
        void* user,
        vise_menu_ext_handle_t* out_handle);

    vise_status_t (VISE_CALL *register_toggle)(
        const char* page_id,
        const char* label,
        const char* description,
        int32_t initial_value,
        vise_menu_toggle_fn fn,
        void* user,
        vise_menu_ext_handle_t* out_handle);

    vise_status_t (VISE_CALL *unregister_item)(
        vise_menu_ext_handle_t handle);

    vise_status_t (VISE_CALL *set_toggle_state)(
        vise_menu_ext_handle_t handle,
        int32_t enabled);
} vise_menu_ext_v1;

typedef const vise_menu_ext_v1* (VISE_CALL *vise_menu_get_ext_v1_fn)(void);

#ifdef __cplusplus
}
#endif

inline bool menu_ext_compatible(const vise_menu_ext_v1* ext) noexcept
{
    return ext != nullptr
        && ext->size >= sizeof(vise_menu_ext_v1)
        && ext->abi_major == VISE_MENU_EXT_ABI_MAJOR;
}

class MenuBridge {
public:
    static constexpr const char* kPageId = "vi_spectator_cam";

    struct Pending {
        bool toggle_changed = false;
        bool desired_active = false;
        float speed_override = 0.0f;
        bool reset_to_player = false;
    };

    void attach() noexcept
    {
#ifdef _WIN32
        HMODULE mod = GetModuleHandleA("vise-menu.asi");
        if (!mod)
            return;
        auto getter = reinterpret_cast<vise_menu_get_ext_v1_fn>(
            reinterpret_cast<void*>(GetProcAddress(mod, "vise_menu_get_ext_v1")));
        if (!getter)
            return;
        const vise_menu_ext_v1* ext = getter();
        if (!menu_ext_compatible(ext))
            return;
        ext_ = ext;

        if (ext_->register_submenu(
                kPageId,
                "Spectator Camera",
                "Free-roam 6-DoF spectator flight camera (F7 / LB+RB+R3).",
                &h_submenu_) != VISE_OK) {
            ext_ = nullptr;
            return;
        }

        (void)ext_->register_toggle(
            kPageId,
            "Spectator Mode",
            "Toggle free-roam flight camera (WASD/L-Stick + RMB/R-Stick + Q/E or LT/RT).",
            0,
            &MenuBridge::on_toggle,
            this,
            &h_toggle_);

        (void)ext_->register_action(
            kPageId,
            "Reset Camera to Player",
            "Snap spectator camera back to current player viewpoint.",
            &MenuBridge::on_reset,
            this,
            &h_reset_);

        (void)ext_->register_action(
            kPageId, "Speed Preset: Slow (6 m/s)",
            "Cinematic close-up / interior speed.",
            &MenuBridge::on_speed_slow, this, &h_slow_);

        (void)ext_->register_action(
            kPageId, "Speed Preset: Normal (18 m/s)",
            "Default exploration speed.",
            &MenuBridge::on_speed_normal, this, &h_normal_);

        (void)ext_->register_action(
            kPageId, "Speed Preset: Fast (55 m/s)",
            "City block traversal speed.",
            &MenuBridge::on_speed_fast, this, &h_fast_);

        (void)ext_->register_action(
            kPageId, "Speed Preset: Turbo (140 m/s)",
            "High-altitude Leonida traversal speed.",
            &MenuBridge::on_speed_turbo, this, &h_turbo_);
#endif
    }

    void detach() noexcept
    {
        if (!ext_)
            return;
        auto drop = [&](vise_menu_ext_handle_t& h) {
            if (h != 0) {
                ext_->unregister_item(h);
                h = 0;
            }
        };
        drop(h_turbo_);
        drop(h_fast_);
        drop(h_normal_);
        drop(h_slow_);
        drop(h_reset_);
        drop(h_toggle_);
        if (h_submenu_ != 0) {
            ext_->unregister_submenu(h_submenu_);
            h_submenu_ = 0;
        }
        ext_ = nullptr;
    }

    void sync_active(bool active) noexcept
    {
        if (ext_ && h_toggle_ != 0) {
            ext_->set_toggle_state(h_toggle_, active ? 1 : 0);
        }
    }

    Pending consume_pending() noexcept
    {
        Pending p{};
        if (toggle_dirty_.exchange(false, std::memory_order_acq_rel)) {
            p.toggle_changed = true;
            p.desired_active = desired_active_.load(std::memory_order_acquire);
        }
        p.speed_override = speed_preset_.exchange(0.0f, std::memory_order_acq_rel);
        p.reset_to_player = reset_req_.exchange(false, std::memory_order_acq_rel);
        return p;
    }

private:
    static void VISE_CALL on_toggle(void* user, int32_t enabled)
    {
        auto* self = static_cast<MenuBridge*>(user);
        self->desired_active_.store(enabled != 0, std::memory_order_release);
        self->toggle_dirty_.store(true, std::memory_order_release);
    }
    static void VISE_CALL on_reset(void* user)
    {
        static_cast<MenuBridge*>(user)->reset_req_.store(true, std::memory_order_release);
    }
    static void VISE_CALL on_speed_slow(void* user)
    {
        static_cast<MenuBridge*>(user)->speed_preset_.store(6.0f, std::memory_order_release);
    }
    static void VISE_CALL on_speed_normal(void* user)
    {
        static_cast<MenuBridge*>(user)->speed_preset_.store(18.0f, std::memory_order_release);
    }
    static void VISE_CALL on_speed_fast(void* user)
    {
        static_cast<MenuBridge*>(user)->speed_preset_.store(55.0f, std::memory_order_release);
    }
    static void VISE_CALL on_speed_turbo(void* user)
    {
        static_cast<MenuBridge*>(user)->speed_preset_.store(140.0f, std::memory_order_release);
    }

    const vise_menu_ext_v1* ext_ = nullptr;
    vise_menu_ext_handle_t h_submenu_ = 0;
    vise_menu_ext_handle_t h_toggle_ = 0;
    vise_menu_ext_handle_t h_reset_ = 0;
    vise_menu_ext_handle_t h_slow_ = 0;
    vise_menu_ext_handle_t h_normal_ = 0;
    vise_menu_ext_handle_t h_fast_ = 0;
    vise_menu_ext_handle_t h_turbo_ = 0;

    std::atomic<bool> toggle_dirty_{false};
    std::atomic<bool> desired_active_{false};
    std::atomic<float> speed_preset_{0.0f};
    std::atomic<bool> reset_req_{false};
};

} // namespace spectator

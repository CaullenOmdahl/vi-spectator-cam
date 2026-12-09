# Peripheral Features & Technical Reference

This document details all peripheral systems shipped in **VI Spectator Cam `v0.1.0`** as well as **planned peripheral features** (with their verified GTA VI `1.0.2.1` VISE SDK and engine camera references).

> **Status Legend**
> - **Implemented (`v0.1.0`):** Active in the current release (`vi-spectator-cam.asi` / `.so`).
> - **Planned:** Roadmap items — not yet exposed as live hotkeys/actions in `v0.1.0`, documented here with their exact verified `1.0.2.1` VISE SDK contracts for contributors and upcoming releases.

---

## 1. Implemented Peripheral Features (`v0.1.0`)

### 1.1 Streaming Focus Follow
As the spectator camera moves away from the player ped, RAGE's world streamer would normally stop loading high-detail interior/exterior assets beyond the player's stream radius.
- **How it works:** On every active tick, `vi-spectator-cam` calls `vise::game::Streaming::set_focus_pos_and_vel(pos, vel)` (`STREAMING::SET_FOCUS_POS_AND_VEL` `0x99BABF1DDA091077`), passing the current spectator coordinates and damped 3D velocity vector.
- **Cleanup:** Deactivating spectator mode or unloading the plugin calls `vise::game::Streaming::clear_focus()` (`STREAMING::CLEAR_FOCUS` `0x1B6C104179335083`) so streaming returns to the local player.
- **Config toggle:** `update_streaming_focus = true` in `vi-spectator-cam.ini`.

### 1.2 Protagonist Freeze & State Restoration
- **How it works:** When entering spectator mode with `freeze_player = true`, `vi-spectator-cam` captures the local player ped handle (`vise::game::Player::local(host).ped()`) and calls `Entity::freeze_entity_position(true)` (`ENTITY::FREEZE_ENTITY_POSITION` `0x294E68AB82610485`, 16-byte entity handle + `BOOL`).
- **Safety:** This prevents the protagonist from drifting, walking off ledges, or reacting unpredictably while WASD / controller inputs drive flight. The handle is un-frozen automatically on deactivate or `vise_plugin_shutdown`.
- **Note on `SET_PLAYER_CONTROL`:** Because GTA VI `1.0.2.1` changed several `PLAYER::*` native parameter layouts compared to GTA V (e.g., taking 16-byte `Ped` handles on wanted/ignore natives), `v0.1.0` relies exclusively on binary-verified `freeze_entity_position` rather than unverified control-lock natives.

### 1.3 Dynamic Speed Control & Damped 6-DoF Flight
- **Live speed multipliers:** Hold `Shift` / `RB` (`boost_mult = 4.0`) for rapid traversal or `Alt` / `LB` (`slow_mult = 0.25`) for tight framing.
- **Base speed stepping:** Tap `]` / `[` (or Numpad `+` / `-` or controller **D-Pad Up / Down**) to multiply/divide base speed by `1.35x`, clamped to `[min_speed, max_speed]` (`1.0 .. 250.0 m/s`).
- **Exponential velocity smoothing:** `spectator::damp_vec3` applies frame-rate-independent exponential smoothing (`1 - exp(-move_damping * dt)`) so camera starts and stops smoothly without sudden pops.
- **Mouse look guard (`require_rmb_to_look`):** Defaults to `true` (hold Right Mouse Button to rotate the camera) so moving the cursor in overlays or `vise-menu.asi` never unexpectedly spins the camera. Set `require_rmb_to_look = false` in `vi-spectator-cam.ini` for always-on mouse look.

### 1.4 Optional VISE Menu Extension (`vise-menu.asi` ABI v1.0)
- **Zero hard dependency:** On startup, `MenuBridge::attach()` probes `GetModuleHandleA("vise-menu.asi")` for `vise_menu_get_ext_v1()`. If `vise-menu.asi` is absent, the plugin runs standalone with hotkey/gamepad controls.
- **Thread-safe handoff:** Menu callbacks run on the overlay/UI thread and only mutate `std::atomic` flags/values consumed on the script tick thread (`MenuBridge::consume_pending()`).
- **Mounted items** under `F4` → **Extensions & Custom Menus** → **Spectator Camera**:
  - `Spectator Mode` (toggle, kept in sync when toggling via `F7` / `LB+RB+R3`)
  - `Reset Camera to Player` (re-seeds camera position, rotation, and FOV from current gameplay viewpoint)
  - `Speed Preset: Slow (6 m/s)`
  - `Speed Preset: Normal (18 m/s)`
  - `Speed Preset: Fast (55 m/s)`
  - `Speed Preset: Turbo (140 m/s)`

### 1.5 Persistent Auto-Generated Configuration (`vi-spectator-cam.ini`)
- Resolved beside `vi-spectator-cam.asi` via `GetModuleFileNameA` on Windows (or current directory on Linux).
- Auto-writes `default_config_text()` on first boot if no INI file exists and clamps all loaded numeric bounds safely.

---

## 2. Planned Peripheral Features (Roadmap & Verified `1.0.2.1` Contracts)

The following peripheral features are **not yet implemented in `v0.1.0`** and are documented with the exact `1.0.2.1` `vise_natives.hpp` / `vise_game.hpp` interfaces already verified in the vendored SDK.

### 2.1 Teleport to Camera *(Planned)*
Warp the player ped—or their current vehicle if seated—to the spectator camera's current position on demand or on exit.
- **Planned behaviors:**
  - **Direct Teleport to Camera (`T` / Menu Action):** Move player (or `Player::current_vehicle()`) to `flight_.pos` facing `flight_.yaw_rad`.
  - **Safe Ground Snap:** Probe downward with `World::get_ground_z_and_normal` (or clear `z` offset by `+1.0 m`) to avoid dropping below terrain/interiors.
  - **Optional Teleport-on-Exit INI setting:** `teleport_on_exit = false` default.
- **Verified VISE SDK APIs (`third_party/vise/vise_game.hpp`):**
  - `vise::game::Entity::set_coords(pos, ...)` / `set_coords_and_heading(pos, yaw_rad, ...)` (`1.0.2.1` heading in **radians**)
  - `vise::game::Player::current_vehicle(bool include_last = false)`
  - `vise::game::World::get_ground_z_and_normal(probe)`

### 2.2 FOV, Roll (Dutch Tilt) & Lens Controls *(Planned)*
Interactive focal-length zooming, horizon roll, and clip-plane tuning for screenshots and PortWatch captures.
- **Planned behaviors:**
  - **Live FOV Zoom:** Mouse wheel / PageUp / PageDown (or dedicated menu sliders) adjusting `flight_.fov_deg` (`10° .. 120°`, with quick reset to gameplay FOV).
  - **Camera Roll / Tilt:** `Z` / `C` keys adjusting `flight_.roll_rad` (`±90°`, reset with `X`), passed directly in rotation order 2 `{pitch_rad, roll_rad, yaw_rad}` to `Freecam::update(...)`.
  - **Near/Far Clip & Motion Blur:** Configurable clip planes and motion-blur suppression while paused/hovering.
- **Verified VISE SDK / Native APIs:**
  - `vise::game::Freecam::set_fov(float fov_deg)` (`CAMERA::SET_CAM_FOV` `0x77262BD6D89991A6`)
  - `vise::game::Camera::set_cam_rot(cam, {pitch, roll, yaw}, 2)` (`CAMERA::SET_CAM_ROT` `0xF52878E69C20597E`)
  - `CAMERA::SET_CAM_NEAR_CLIP` (`0x8D59EC9B56DBFD7D`), `CAMERA::SET_CAM_FAR_CLIP` (`0x09CFDEEEA1CD7E84`), `CAMERA::SET_CAM_MOTION_BLUR_STRENGTH` (`0x9BE7E061BA0276EC`), `CAMERA::_SET_LENS_MODEL_OF_CAM` (`0xDFA4DD96B0DE810E`)

### 2.3 Clean Capture Mode: HUD, Minimap & Time/PostFX Helpers *(Planned)*
One-key clean framing for screenshots and benchmark captures.
- **Planned behaviors:**
  - **Hide HUD / Radar Toggle:** Suppress HUD and minimap while Spectator Mode is active (`hide_hud_in_spectator` INI option + menu toggle).
  - **Time-of-Day & Slow-Motion Shortcuts:** Hold/toggle bullet-time (`World::set_slow_motion`) or step clock hour/weather when staging lighting tests.
- **Verified VISE SDK / Native APIs:**
  - `vise::game::Hud` (`third_party/vise/vise_game.hpp`) and `CAMERA::SET_CAM_CONTROLS_MINI_MAP_HEADING` (`0x59FFED67E470C31A`)
  - `vise::game::World::set_slow_motion(factor)` / `reset_time_scale()` / `set_clock_time(...)` / weather hashes (`kWeatherSun`, `kWeatherRain`, `kWeatherFog`, `kWeatherThunder`, etc.)
  - `vise::game::PostFx` / `CAMERA::_SET_PHOTO_MODE_FILTER_SETTINGS` (`0xE7F3E8D743D569FC`)

### 2.4 Entity / Ped Lock-On & Orbit Spectator Mode *(Planned)*
Attach and orbit NPCs, vehicles, or partners (closer to classic multiplayer spectator cam) using RAGE scripted camera attachment.
- **Planned behaviors:**
  - **Select Nearest / Crosshair Target:** Raycast from spectator forward vector (`World` raycast) or cycle nearby peds/vehicles.
  - **Orbit & Look-At:** Offset spherical orbit distance/yaw/pitch around the target entity while keeping `Streaming::set_focus_entity(target)` active so assets around the spectated entity stay loaded.
- **Verified VISE SDK / Native APIs:**
  - `CAMERA::ATTACH_CAM_TO_ENTITY` (`0x904F5A6D023F2080`), `CAMERA::POINT_CAM_AT_ENTITY` (`0xF8B2C59E03D79819`), `CAMERA::DETACH_CAM` (`0x14AA6AA9FA4BE224`)
  - `vise::game::Streaming::set_focus_entity(entity)` (`STREAMING::SET_FOCUS_ENTITY` `0x70B42CF66AA5122A`)

### 2.5 Collision Probe & Waypoint Jump *(Planned)*
- **Collision Guard (`no_clip = false` option):** Ray-probe forward displacement before integrating position so camera respects walls when desired.
- **Preset Bookmarks:** Save/recall `(x, y, z, pitch, yaw, fov)` slots in `vi-spectator-cam.ini` for repeatable benchmark/visual-regression viewpoints.

---

## 3. Native Engine Camera Reference (`1.0.2.1` Scarlett Master)

Documented here for reverse-engineering parity and explaining why `vi-spectator-cam` targets VISE's scripted camera pipeline rather than patching engine globals directly:

| Component / Symbol | JOAAT32 | Observed Location (`ImageBase 0x140000000`) | Notes |
|---|---|---|---|
| `camManager::Init` director table | — | `0x145715680..0x14571585e` | Instantiates all 12 camera directors via factory `0x140d9c4b0` |
| `camGameplayDirector` | `0x3e9ed27f` | Singleton `0x1499fece8` | Active player camera |
| `camScriptDirector` | `0x3a15a7c6` | Singleton `0x1499fecf0` | Owns `DEFAULT_ANIMATED_CAMERA` (`0x397ed48c`) and `camScriptedFlyCamera` (`0x664d5623`, `.text` `0x14322bbdc`) used by VISE `Freecam` |
| `camDebugDirector` | `0x9b676d1b` | Singleton `0x1498c1488`, vtable `0x1465b1c60` | Built-in engine debug director (master-gated) |
| `FreeCamera` (`camDebugDirector` cam) | `0xa1790424` | `GetFreeCamera` `0x1441a3d30`, `ActivateFreeCamera` `0x1441a3d90`, mode machine `0x140be06f0`, vtable `0x1465b1d80` | Native debug `FreeCamera` compiled into master binary (`[this+0x280]` mode, `[rcx+0x4a0]` pos, `[rcx+0x4c0]` float) |
| `camMarketingDirector` | `0xbcd9177b` | Singleton `0x1498c1490` | Compiled marketing director stubbed/minimal in master |
| `PhotoMode` / `PHOTO_MODE` | `0xe1b6886f` / `0x440059d3` | `.text` `0x144224710`, `.rdata` `0x1461ca998` / `0x1461b2b10` | Photo mode camera state selector |

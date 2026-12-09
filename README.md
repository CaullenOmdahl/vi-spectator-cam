# VI Spectator Cam

Free-roam 6-DoF spectator camera plugin (`vi-spectator-cam.asi` / `.so`) for **GTA VI (1.0.2.1)** using the open-source **[VISE (VI Script Extender)](https://github.com/letilav0/VISE)** C11 ABI 1.1.

Built for offline single-player testing, world inspection, and PortWatch visual captures. Contains **zero game files** and zero proprietary binaries.

## Features

- **Smooth 6-DoF Free-Roam Flight**: Explore freely anywhere in the map without clipping into terrain or moving the protagonist.
- **Keyboard + Mouse & XInput Gamepad Controls**: Smooth exponential velocity damping, boost/slow multipliers, and live speed stepping.
- **Streaming Focus Follow**: Automatically updates `STREAMING::SET_FOCUS_POS_AND_VEL` as the camera flies so world geometry and textures stream in around the spectator position (`CLEAR_FOCUS` on exit).
- **Optional VISE Menu Integration**: Registers a **Spectator Camera** submenu under VISE Menu (`F4`) → *Extensions & Custom Menus* when `vise-menu.asi` is loaded (toggle, reset to player, and Slow / Normal / Fast / Turbo speed presets).
- **Pure VISE ABI 1.1**: No custom DX11/DX12 overlay hooks, no hard-coded exe patching; uses VISE's binary-verified `1.0.2.1` radians camera contract (`vise::game::Freecam`).

## Install

Requires **[VISE](https://github.com/letilav0/VISE/releases/latest)** (`v1.x` / ABI 1.1).

1. Drop **`vi-spectator-cam.asi`** into your VISE **`plugins/`** directory next to your runner `.exe` (for example `plugins/vi-spectator-cam.asi`).
2. *(Linux `xmem` runners)*: Drop **`vi-spectator-cam.so`** into `plugins/`.
3. Launch the game. A default `vi-spectator-cam.ini` is written next to the plugin on first run.

## Controls

| Action | Keyboard & Mouse | Xbox / XInput Gamepad |
|---|---|---|
| Toggle Spectator Camera | **`F7`** *(configurable)* | **`LB + RB + R3`** |
| Move Forward / Back / Strafe | **`W / S / A / D`** | **Left Stick** |
| Look Around | **Hold `RMB` + Mouse** *(or set `require_rmb_to_look = false`)* | **Right Stick** |
| Ascend / Descend | **`E` / `Q`** (or `Space` / `Ctrl`) | **`RT` / `LT`** |
| Boost Speed (`4x`) | **Hold `Shift`** | **Hold `RB`** |
| Slow Speed (`0.25x`) | **Hold `Alt`** | **Hold `LB`** |
| Step Base Speed Up / Down | **`]` / `[`** (or Numpad `+` / `-`) | **D-Pad Up / Down** |
| VISE Menu Controls | `F4` → *Extensions & Custom Menus* → *Spectator Camera* | Same |

## Peripheral Features & Roadmap

See **[docs/peripheral-features.md](docs/peripheral-features.md)** for full details, configuration keys, and verified `1.0.2.1` VISE SDK / engine references covering:

- **Shipped in `v0.1.0`:**
  - **Streaming Focus Follow:** Keeps world geometry, interiors, and textures loaded around the flying camera (`STREAMING::SET_FOCUS_POS_AND_VEL` / `CLEAR_FOCUS`).
  - **Protagonist Freeze & State Restore:** Automatically freezes the local ped while flying and restores state cleanly on exit or plugin unload.
  - **VISE Menu Submenu (`vise-menu.asi`):** Adds toggle, `Reset Camera to Player`, and Slow/Normal/Fast/Turbo (`6 / 18 / 55 / 140 m/s`) presets under *Extensions & Custom Menus*.
  - **Persistent Config (`vi-spectator-cam.ini`):** Auto-generated settings beside the `.asi`.
- **Planned (documented with verified `1.0.2.1` SDK hooks in [docs/peripheral-features.md](docs/peripheral-features.md)):**
  - **Teleport to Camera:** Warp player (or current vehicle) to camera position with `get_ground_z_and_normal` ground snap and optional `teleport_on_exit`.
  - **FOV, Roll (Dutch Tilt) & Lens Controls:** Interactive zoom, horizon tilt, near/far clip, and motion-blur controls.
  - **Clean Capture Mode:** HUD/minimap suppression, slow-motion (`set_slow_motion`), time/weather/PostFX helpers.
  - **Entity / Ped Follow & Orbit:** Attach/point at targeted peds or vehicles with entity streaming focus (`SET_FOCUS_ENTITY`).
  - **Bookmarks & Optional Camera Collision:** Saved `(pos, rot, fov)` camera slots for repeatable visual captures.

## Configuration (`vi-spectator-cam.ini`)

```ini
[spectator]
toggle_vk = 0x76          ; Win32 VK code (0x76 = F7, 0x77 = F8, 0x78 = F9)
base_speed = 18.0         ; m/s
min_speed = 1.0
max_speed = 250.0
boost_mult = 4.0
slow_mult = 0.25
mouse_sensitivity = 0.0028
stick_sensitivity = 2.4   ; rad/s
stick_deadzone = 0.14
move_damping = 14.0
invert_y = false
require_rmb_to_look = true
update_streaming_focus = true
freeze_player = true
```

## Build from Source

Vendored VISE headers sit in `third_party/vise/` under the MIT license.

### Windows `.asi` (MinGW-w64 cross-compile on Linux)

```bash
mkdir -p dist
x86_64-w64-mingw32-g++ -std=c++20 -O2 -s -Wall -Wextra -Werror -shared \
  -static -static-libgcc -static-libstdc++ \
  -isystem third_party/vise -Isrc src/main.cpp -o dist/vi-spectator-cam.asi
```

### Windows `.asi` (MSVC via CMake)

```bash
cmake -B build -G "Visual Studio 17 2022" -A x64 -DVI_SPECTATOR_BUILD_TESTS=OFF
cmake --build build --config Release
```

### Linux `.so` & Host Unit Tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Technical Notes

- **Why a VISE scripted Freecam over engine debug-director patching?** Binary analysis of `1.0.2.1` (`game_scarlett_master.exe`) confirms native `camDebugDirector` (`0x9b676d1b`), `FreeCamera` (`0xa1790424`), and `camMarketingDirector` (`0xbcd9177b`) remain compiled into the binary, alongside script `CAMERA` controls (`camScriptDirector` / `DEFAULT_ANIMATED_CAMERA`). Driving the camera via VISE's binary-verified `1.0.2.1` natives (`CAMERA::CREATE_CAMERA`, `CAMERA::SET_CAM_COORD`/`ROT`/`FOV`, `CAMERA::RENDER_SCRIPT_CAMS`, and `STREAMING::SET_FOCUS_POS_AND_VEL`) keeps the mod portable across runners (Larp/CNF, Darner, MiniXS, VIctory, ReVIctory, Vesper) without executable patching.
- **Rotations in `1.0.2.1`**: Camera rotations use **radians** (order 2: pitch X, roll Y, yaw Z; `yaw = 0` faces `+Y` North).

## License

[MIT](LICENSE)

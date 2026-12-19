# vise-advance-control

[English](README.md) | [简体中文](README-ZHC.md)

[![Build and test](https://github.com/Shaun-Fong/vise-advance-control/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Shaun-Fong/vise-advance-control/actions/workflows/ci.yml)

<p align="center">
  <a href="docs/1.png"><img src="docs/1.png" width="280" alt="Advance Control preview 1"></a>
  <a href="docs/2.png"><img src="docs/2.png" width="280" alt="Advance Control preview 2"></a>
  <a href="docs/3.png"><img src="docs/3.png" width="280" alt="Advance Control preview 3"></a>
</p>

`vise-advance-control` is a VISE mod that improves keyboard and mouse input for GTA VI.

Unlike Xbox input or the keyboard-and-mouse input built into runners such as Victory and LARP, Advance Control does not use one fixed control scheme. Instead, it splits the character's input into distinct states. On foot, aiming, melee, ground vehicles, aircraft, bicycles, swimming, parachuting, radio, phone, and menus each have their own binding table, and every binding can inherit, override, or disable the mapping it would otherwise use. The result is one universal, state-aware control system with maximum freedom to customize your controls.

## Highlights

- **State-aware controls** — separate mappings for on-foot movement, aiming, melee, vehicles, swimming, parachuting, radio, phone, menus, and more, with per-state inheritance and overrides.
- **Proper keyboard-and-mouse support** — blocks duplicate game/runner input, turns keys, mouse buttons, and the wheel into controller input, supports analog trigger ramps, and offers mouse-to-stick plus native 1:1 aiming.
- **Maximum customization** — plain-text keymaps reload live, several keys can share one controller button, individual bindings can be disabled per state, and custom key icons can be swapped in.
- **Built for VISE** — switches and reload live in the VISE in-game menu, with optional state toasts, diagnostics, and icon replacement.

## Requirements

- **VISE v0.5.0 or newer** (plugin ABI 1.5; tested with VISE v0.7.1).

## Configuration Guide

Advance Control is configured with plain-text INI files. No build step is needed to change controls.

### Files and folders

```text
<VISE directory>/plugins/
├── advance_control.asi
├── advance_control.ini              # main switches (next to the ASI)
└── advance_control/
    ├── keymap.ini                   # shipped default mappings; edit as needed
    ├── keymap.template.ini          # English reference template
    ├── keymap.template-ZHC.ini      # Chinese reference template
    └── icon/                        # key icon PNGs (92 shipped)
```

`advance_control.ini` is always read from the folder containing `advance_control.asi`. Key bindings, templates, icons, and diagnostic files live in the `advance_control` folder beside it. The release package already contains a ready-to-use starting layout.

### Main switches: `advance_control.ini`

| Key | Shipped | Meaning |
|---|---|---|
| `enabled` | `1` | Master switch for input blocking, key mapping, and key-icon replacement. Toggles from the in-game menu are saved back here. |
| `debug` | `0` | `1` enables verbose logs, diagnostic files, trace dumps, and in-game state toasts. |
| `icon_block` | `1` | Compatibility key; follows `enabled` after loading. |
| `virtual_pad` | `1` | Keeps the virtual pad present from game start so Advanced Control can be toggled mid-game. If `0`, Advanced Control must be enabled before the game starts. |
| `camera_walk_disable` | `1` | Disable camera auto-centering on foot. |
| `camera_ground_disable` | `1` | Disable camera auto-centering in ground vehicles. |
| `camera_air_disable` | `1` | Disable camera auto-centering in aircraft. |
| `camera_boat_disable` | `1` | Disable camera auto-centering in boats. |

If `advance_control.ini` is missing, the plugin starts with Advanced Control off (`enabled=0`) and `debug=0`; omitted keys keep their built-in defaults. Changes to this file are applied when the plugin loads, so restart or reload VISE after editing it. Use one `key=value` per line and put comments on their own lines (`#` or `;`) — do not append comments after a value.

Open the VISE in-game extension menu with `F4` to toggle Advanced Control or reload the keymap. Emergency disable: `Ctrl+Alt+Shift+F12`.

### Key bindings: `keymap.ini`

`keymap.ini` maps keyboard and mouse input to a virtual Xbox controller, with a separate table for each state. The package ships the fixed default `advance_control/keymap.ini`, with gameplay bindings already filled in and ready to edit. The English and Chinese templates remain available as clean references.

Basic syntax:

```ini
; Left side  = controller button (or stick direction)
; Right side = keyboard/mouse key(s); commas map several keys to one button
[on_foot]
A = Space
B = Q, E          ; both Q and E press B
X = Mouse1
DpadLeft = Tab

[aiming]
X = none          ; explicitly unmapped while aiming

[vehicle_land]
LT = S
RT = W

[radio]
RSUp = W          ; in the radio state, stick keys win over same-key buttons
RSDown = S
```

Rules that matter most:

- Left-hand names: `A B X Y LB RB LT RT LS RS View Menu DpadUp DpadDown DpadLeft DpadRight`, plus the stick directions `LSUp LSDown LSLeft LSRight RSUp RSDown RSLeft RSRight`.
- Right-hand names are case-insensitive: `A–Z`, `0–9`, `F21`–`F24` (`F1`–`F20` are reserved and cannot be bound), `Space`, `Enter`, `Tab`, `Esc`, `Backspace`, `Delete`, `Insert`, `Home`, `End`, `PageUp`, `PageDown`, `Up`, `Down`, `Left`, `Right`, `CapsLock`, `LShift`, `RShift`, `LCtrl`, `RCtrl`, `LAlt`, `RAlt`, `Mouse1`–`Mouse5` (left, right, middle, 4, 5), `WheelUp`, and `WheelDown`. `Shift`/`Ctrl`/`Alt` match either side. The template header has the complete reference.
- Empty value = inherit from the fallback table. `none` = explicitly unmapped in that state. On a stick direction, `none` also disables the global `[sticks]` fallback.
- `;` starts a comment and may be used at the end of a line.

State sections and fallbacks:

| Section | Used when | Falls back to |
|---|---|---|
| `[mouse]` | Mouse-look settings | — |
| `[analog]` | Trigger ramp settings | — |
| `[sticks]` | Global default for all stick directions | — |
| `[on_foot]` | On foot | — |
| `[aiming]` | Aiming | `[on_foot]` |
| `[melee]` | Melee | `[on_foot]` |
| `[vehicle_land]` | Ground vehicles | — |
| `[vehicle_air]` | Aircraft | — |
| `[bicycle]` | Bicycles | `[vehicle_land]` |
| `[swimming]` | Swimming and diving | `[on_foot]` |
| `[parachute]` | Parachuting | `[on_foot]` |
| `[menu]` | Game menus and pause screens (not the VISE `F4` menu) | No button fallback; empty stick directions use `[sticks]` |
| `[phone]` | Phone UI or phone in hand | `[on_foot]` |
| `[radio]` | Radio controls/menu (hold `DpadLeft`) | State active before the radio opened (`DpadLeft` keeps its base mapping; `View`/`Menu` are unmapped) |

When several states apply at once, the highest-priority one wins: `phone > menu > radio > parachute > swimming > bicycle > vehicle_air > vehicle_land > aiming > melee > on_foot`. In `[radio]`, keys used by the resolved stick directions take priority over button bindings on the same key (except `DpadLeft`).

Mouse look and triggers:

- **Mouse to right stick**: in `[mouse]`, set `RightStick = 1`. `Sensitivity` is a percentage (5–1000; 100 fills the stick at about 20 pixels/frame) and `InvertY = 1` flips vertical look.
- **Native 1:1 aim**: in `[mouse]`, set `NativeAim = 1` with `RightStick = 0` to bypass stick quantization and add mouse movement directly to the game's look input. Tune `AimSensitivityX` and `AimSensitivityY` (default `0.0015` radians/count; minimum `0.0001`, no upper limit). Do not enable both `RightStick = 1` and `NativeAim = 1`, or the mouse is counted twice.
- **Analog triggers**: in `[analog]`, set `LT = 1` and/or `RT = 1` to ramp a trigger from 0 to full while held. `RampMs` (default `250`) controls press time and `ReleaseMs` (default `120`) controls release time; `0` keeps digital full-on/full-off.

The plugin checks `keymap.ini` for changes about once per second and reloads it automatically, so you can tune bindings while the game is running. You can also trigger a reload from the in-game menu. If the file contains an unknown button or key name, it is rejected as a whole and the previous valid mapping remains active.

To customize button prompts, replace PNGs in `advance_control/icon/` using the key name as the filename (for example `W.png`, `Space.png`, or `Mouse1.png`). When a button has several bound keys, the first key's icon is used. The package includes 92 default icons.

For state-detection details, radio/phone rules, diagnostics, and complete behavior, see [advance_control/README.md](advance_control/README.md).

## Contents

| Path | Description |
|---|---|
| `advance_control/` | Plugin source, fixed default keymap, English/Chinese keymap templates, runtime icons, packaging default config, tools, and full documentation |
| `custom-plugins/player_state.hpp` | Shared player-state library (header-only) |
| `custom-plugins/third_party/minhook/` | MinHook x64 API hooking library (BSD-2-Clause; see its `LICENSE.txt`) |
| `custom-plugins/CMakeLists.txt` | Standalone build script (target `advance_control_asi`) |
| Build output under `custom-plugins/` | `advance_control.asi` |
| `sdk/include/` | VISE plugin ABI headers |
| `core/include/vise/game_ui.hpp` | VISE GameUI native bridge ABI header |
| `tests/` | Offline unit tests (keymap, keymap templates, player_state, radio_guard, game_menu including map detection and the View-press early icon hint, gameui) |
| `scripts/package-advance-control.ps1` | Stages the distributable package (`plugins/...`) |

## Build

Requires Windows x64, MSVC with C++20 support, and CMake 3.20+. Run these commands from the repository root:

```powershell
# If cmake is not on PATH, use the cmake.exe bundled with Visual Studio
cmake -S custom-plugins -B build-zhc\custom-plugins -A x64
cmake --build build-zhc\custom-plugins --config Release --target advance_control_asi
```

The output path is fixed at `custom-plugins\advance_control.asi`.

## Tests

The tests also use MSVC and CMake. Run from the repository root:

```powershell
# If cmake/ctest are not on PATH, use the matching tools bundled with Visual Studio
cmake -S tests -B build-zhc\tests -A x64
cmake --build build-zhc\tests --config Release
ctest --test-dir build-zhc\tests -C Release --output-on-failure
```

Offline coverage includes: `keymap` parsing and hot reload, English/Chinese keymap template validation, `player_state` classification and phone state, `radio_guard` menu protection, `game_menu` HUD Screen Table / Out-of-Play flag / MapInputHandler map-detection reads (direct and fallback paths), and the `debug` gating of `gameui` state toasts (`debug=0` suppresses them; `debug=1` sends them and cancels the previous toast). The `gameui` test also covers locating/validating a v1 table that VISE 0.7.1 extended in place (larger `size`, same version), and the `game_menu` test covers switching to `menu` as soon as the map input handler updates without waiting for the MapCam widget to become visible, plus the View-press early map icon hint (arming, state gating, and clearing on real map update/uninstall).

The standalone repository keeps only the plugin sources, the build target, and offline unit tests. The `camtest`, offline host, and other live-game/integration fixtures mentioned in `advance_control/README.md` are not included in this repository.

## Packaging

After building the ASI, stage the distributable package from the repository root:

```powershell
pwsh -NoProfile -File scripts\package-advance-control.ps1
```

The default staging directory is `build\package`:

```text
build\package\plugins\advance_control.asi
build\package\plugins\advance_control.ini          # enabled=1 by default
build\package\plugins\advance_control\keymap.ini    # fixed default mapping (advance_control\keymap.ini)
build\package\plugins\advance_control\keymap.template.ini
build\package\plugins\advance_control\keymap.template-ZHC.ini
build\package\plugins\advance_control\icon\*.png    # 92 runtime icons
```

The plugin resolves its data directory relative to the ASI: `advance_control.ini` sits next to `advance_control.asi`, while `keymap.ini`, the templates, and `icon\` go inside the `advance_control\` folder next to the ASI. CI uploads the staged folder as the `advance_control-package` artifact; GitHub stores artifacts as ZIP files, so the downloaded ZIP has `plugins\` at its top level and extracts directly into a VISE `plugins\` folder. Extract it into the VISE runner's `plugins` directory or merge the `plugins` folder with an existing installation.

## Continuous Integration

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) automatically builds `advance_control.asi`, compiles and runs the CTests under `tests/`, stages and verifies the release package on `windows-latest`, and uploads the zipped package as the `advance_control-package` artifact. Pushing a `v*` tag also publishes a GitHub Release with `advance_control-<version>-windows-x64.zip` attached.

## Known Issues

- Some missions may not be controllable with the mouse. For example, in the boat-cleaning mission, native 1:1 mouse aim (`NativeAim`) does not hook the right stick, so you can only use the right-stick mapping keys (`I`/`J`/`K`/`L` by default) to move the right stick and adjust the water gun.

## Origin and License

The plugin sources and shared dependencies were imported from [Shaun-Fong/VISE](https://github.com/Shaun-Fong/VISE) at commit `0c7295f` (advance_control 0.17.25).

This repository is licensed under the GNU General Public License v3.0 (GPL-3.0); see [LICENSE](LICENSE). MinHook is licensed under BSD-2-Clause; see [custom-plugins/third_party/minhook/LICENSE.txt](custom-plugins/third_party/minhook/LICENSE.txt).

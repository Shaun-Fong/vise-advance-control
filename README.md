# vise-advance-control

[English](README.md) | [简体中文](README-ZHC.md)

[![Build and test](https://github.com/Shaun-Fong/vise-advance-control/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Shaun-Fong/vise-advance-control/actions/workflows/ci.yml)

Standalone source repository for `advance_control.asi`, the advanced controls plugin for VISE (GTA VI 1.0.2.1 x64).

For full feature documentation, keymap syntax, diagnostics, and version history, see [advance_control/README.md](advance_control/README.md).

## Contents

| Path | Description |
|---|---|
| `advance_control/` | Plugin source, English/Chinese keymap templates, runtime icons, packaging default config, tools, and full documentation |
| `custom-plugins/player_state.hpp` | Shared player-state library (header-only) |
| `custom-plugins/third_party/minhook/` | MinHook x64 API hooking library (BSD-2-Clause; see its `LICENSE.txt`) |
| `custom-plugins/CMakeLists.txt` | Standalone build script (target `advance_control_asi`) |
| Build output under `custom-plugins/` | `advance_control.asi` |
| `sdk/include/` | VISE plugin ABI headers |
| `core/include/vise/game_ui.hpp` | VISE GameUI native bridge ABI header |
| `tests/` | Offline unit tests (keymap, keymap templates, player_state, radio_guard, game_menu, gameui) |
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

Offline coverage includes: `keymap` parsing and hot reload, English/Chinese keymap template validation, `player_state` classification and phone state, `radio_guard` menu protection, `game_menu` HUD Screen Table / Out-of-Play flag reads (direct and fallback paths), and the `debug` gating of `gameui` state toasts (`debug=0` suppresses them; `debug=1` sends them and cancels the previous toast).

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
build\package\plugins\advance_control\keymap.ini    # default key mapping (English template)
build\package\plugins\advance_control\keymap.template.ini
build\package\plugins\advance_control\keymap.template-ZHC.ini
build\package\plugins\advance_control\icon\*.png    # 92 runtime icons
```

The plugin resolves its data directory relative to the ASI: `advance_control.ini` sits next to `advance_control.asi`, while `keymap.ini`, the templates, and `icon\` go inside the `advance_control\` folder next to the ASI. CI uploads the staged folder as the `advance_control-package` artifact; GitHub stores artifacts as ZIP files, so the downloaded ZIP has `plugins\` at its top level and extracts directly into a VISE `plugins\` folder. Extract it into the VISE runner's `plugins` directory or merge the `plugins` folder with an existing installation.

## Continuous Integration

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) automatically builds `advance_control.asi`, compiles and runs the CTests under `tests/`, stages and verifies the release package on `windows-latest`, and uploads the zipped package as the `advance_control-package` artifact. Pushing a `v*` tag also publishes a GitHub Release with `advance_control-<version>-windows-x64.zip` attached.

## Known Issues

- The key icons shown in prompts are inaccurate.

## Origin and License

The plugin sources and shared dependencies were imported from [Shaun-Fong/VISE](https://github.com/Shaun-Fong/VISE) at commit `0c7295f` (advance_control 0.17.25).

This repository is licensed under the GNU General Public License v3.0 (GPL-3.0); see [LICENSE](LICENSE). MinHook is licensed under BSD-2-Clause; see [custom-plugins/third_party/minhook/LICENSE.txt](custom-plugins/third_party/minhook/LICENSE.txt).

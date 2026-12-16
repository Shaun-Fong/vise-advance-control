# vise-advance-control

[English](README.md) | [简体中文](README-ZHC.md)

[![Build and test](https://github.com/Shaun-Fong/vise-advance-control/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Shaun-Fong/vise-advance-control/actions/workflows/ci.yml)

`advance_control.asi` 的独立源码仓库：VISE 的高级控制插件（GTA VI 1.0.2.1 x64）。

完整功能、按键映射语法、诊断说明和版本历史见 [advance_control/README.md](advance_control/README.md)。

## 目录

| 路径 | 内容 |
|---|---|
| `advance_control/` | 插件自有源码、中英双语按键映射模板、运行时图标、发布包默认配置、工具与完整说明 |
| `custom-plugins/player_state.hpp` | 玩家状态共享库（header-only） |
| `custom-plugins/third_party/minhook/` | MinHook x64 API 钩子（BSD-2-Clause，见其 `LICENSE.txt`） |
| `custom-plugins/CMakeLists.txt` | 独立构建脚本（目标 `advance_control_asi`） |
| `custom-plugins/` 下的构建输出 | `advance_control.asi` |
| `sdk/include/` | VISE 插件 ABI 头文件 |
| `core/include/vise/game_ui.hpp` | VISE GameUI 原生桥 ABI 头文件 |
| `tests/` | 离线单元测试（keymap、双语 keymap 模板、player_state、radio_guard、game_menu、gameui） |
| `scripts/package-advance-control.ps1` | 生成可分发发布包（`plugins/...`） |

## 构建

需要 Windows x64、支持 C++20 的 MSVC 和 CMake 3.20+。在仓库根目录执行：

```powershell
# 若 cmake 不在 PATH，用 Visual Studio 自带的 cmake.exe
cmake -S custom-plugins -B build-zhc\custom-plugins -A x64
cmake --build build-zhc\custom-plugins --config Release --target advance_control_asi
```

产物固定为 `custom-plugins\advance_control.asi`。

## 测试

测试同样使用 MSVC 和 CMake，在仓库根目录执行：

```powershell
# 若 cmake/ctest 不在 PATH，用 Visual Studio 自带的同名工具
cmake -S tests -B build-zhc\tests -A x64
cmake --build build-zhc\tests --config Release
ctest --test-dir build-zhc\tests -C Release --output-on-failure
```

离线测试覆盖：`keymap` 解析与热重载、英文/中文 keymap 模板完整性、`player_state` 分类与手机状态、`radio_guard` 菜单保护、`game_menu` 的 HUD Screen Table / Out-of-Play 标志读取（direct 和 fallback 两条路径），以及 `gameui` 状态 toast 的 `debug` 门控（`debug=0` 不发送、`debug=1` 发送并取消上一条）。

独立仓库只保留插件源码、构建目标和离线单元测试；`advance_control/README.md` 中提到的 `camtest`、离线宿主等实机/集成夹具没有包含在本仓库中。

## 打包

构建 ASI 后，在仓库根目录生成发布包：

```powershell
pwsh -NoProfile -File scripts\package-advance-control.ps1
```

默认输出目录是 `build\package`：

```text
build\package\plugins\advance_control.asi
build\package\plugins\advance_control.ini          # 默认 enabled=1
build\package\plugins\advance_control\keymap.ini    # 默认按键映射（英文模板）
build\package\plugins\advance_control\keymap.template.ini
build\package\plugins\advance_control\keymap.template-ZHC.ini
build\package\plugins\advance_control\icon\*.png    # 92 张运行时图标
```

插件按 `.asi` 所在目录解析数据目录：`advance_control.ini` 和 `.asi` 放在同一层，`keymap.ini`、中英模板和 `icon\` 放在同层的 `advance_control\` 文件夹。CI 会把上面的目录作为 `advance_control-package` artifact 上传；GitHub 的 artifact 本身就是 ZIP，下载后顶层就是 `plugins\`，直接解压到 VISE 运行器的 `plugins` 目录（或与现有 `plugins` 目录合并）即可。

## 持续集成

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) 在 `windows-latest` 上自动构建 `advance_control.asi`、编译并运行 `tests/` 下的 CTest、生成并校验发布包，最后把 ZIP 包作为 `advance_control-package` artifact 上传。推送匹配 `v*` 的标签时，还会发布一个 GitHub Release，并附带 `advance_control-<版本号>-windows-x64.zip`。

## 已知问题

- 提示中的按键图标不准确。

## 来源与许可

本仓库的插件源码及共享依赖从 [Shaun-Fong/VISE](https://github.com/Shaun-Fong/VISE) 的提交 `0c7295f`（advance_control 0.17.25）导入。

本仓库代码以 GNU General Public License v3.0（GPL-3.0）发布，见 [LICENSE](LICENSE)。MinHook 使用 BSD-2-Clause 许可证，见 [custom-plugins/third_party/minhook/LICENSE.txt](custom-plugins/third_party/minhook/LICENSE.txt)。

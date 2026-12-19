# vise-advance-control

[English](README.md) | [简体中文](README-ZHC.md)

[![Build and test](https://github.com/Shaun-Fong/vise-advance-control/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Shaun-Fong/vise-advance-control/actions/workflows/ci.yml)

<p align="center">
  <a href="docs/1.png"><img src="docs/1.png" width="280" alt="Advance Control 预览 1"></a>
  <a href="docs/2.png"><img src="docs/2.png" width="280" alt="Advance Control 预览 2"></a>
  <a href="docs/3.png"><img src="docs/3.png" width="280" alt="Advance Control 预览 3"></a>
</p>

`vise-advance-control` 是一个适用于 VISE 的键盘鼠标输入增强模组，让 GTA VI 在键鼠操作下也能获得自然、顺手的体验。

与 Xbox 原生输入，以及 Victory、LARP 等运行器自带的键鼠输入不同，Advance Control 不使用一套固定的映射方案，而是把角色输入按所处状态拆分：步行、瞄准、近战、地面载具、飞行器、自行车、游泳、跳伞、电台、手机和菜单各自拥有独立的按键表，每一项绑定都可以按需继承、覆盖或禁用。由此得到一套通用的状态化操控体系，同时拥有最大的修改自由度。

## 特性亮点

- **按状态操控** —— 步行、瞄准、近战、载具、游泳、跳伞、电台、手机和菜单等状态各有独立映射，支持按状态继承与覆盖。
- **真正的键鼠支持** —— 屏蔽游戏或运行器的重复输入，把键盘、鼠标按键和滚轮映射为手柄输入；支持扳机渐进、鼠标转摇杆和原生 1:1 瞄准。
- **最大的修改自由度** —— 纯文本按键表支持热重载，一个按钮可绑定多个键，每个状态都可单独禁用绑定，并可替换按键图标。
- **VISE 原生集成** —— 开关与重载位于 VISE 游戏内菜单，可选状态 toast、诊断日志和图标替换。

## 环境要求

- **VISE v0.5.0 或更高版本**（插件 ABI 1.5；已在 VISE v0.7.1 上测试）。

## 配置修改指南

Advance Control 使用纯文本 INI 文件配置，修改按键不需要重新构建。

### 文件与目录

```text
<VISE 目录>/plugins/
├── advance_control.asi
├── advance_control.ini              # 主开关（与 ASI 同目录）
└── advance_control/
    ├── keymap.ini                   # 自带默认映射，可自行修改
    ├── keymap.template.ini          # 英文参考模板
    ├── keymap.template-ZHC.ini      # 中文参考模板
    └── icon/                        # 按键图标 PNG（自带 92 张）
```

`advance_control.ini` 始终从 `advance_control.asi` 所在目录读取；按键映射、模板、图标和诊断文件都放在同级的 `advance_control` 文件夹里。发布包已经包含可以直接使用的初始配置。

### 主开关：`advance_control.ini`

| 键名 | 发布包默认 | 说明 |
|---|---|---|
| `enabled` | `1` | 总开关：输入屏蔽、按键映射与按键图标替换。在游戏内菜单切换后会自动写回。 |
| `debug` | `0` | `1` 时输出详细日志、诊断文件、trace dump 和游戏内状态 toast。 |
| `icon_block` | `1` | 兼容键；加载后跟随 `enabled`。 |
| `virtual_pad` | `1` | 让虚拟手柄从游戏启动起就存在，便于中途开关高级控制；设为 `0` 时必须在启动游戏前开启高级控制。 |
| `camera_walk_disable` | `1` | 关闭步行时的相机自动回正。 |
| `camera_ground_disable` | `1` | 关闭地面载具的相机自动回正。 |
| `camera_air_disable` | `1` | 关闭飞行器的相机自动回正。 |
| `camera_boat_disable` | `1` | 关闭船只的相机自动回正。 |

如果 `advance_control.ini` 不存在，插件启动时默认关闭高级控制（`enabled=0`）且 `debug=0`；省略的键保留内置默认值。修改此文件后需要重新加载插件或重启 VISE 才会生效。每行只写一个 `key=value`，注释必须独占一行（`#` 或 `;`），不要在值后面追加注释。

按 `F4` 打开 VISE 游戏内扩展菜单，可以开关高级控制或重载按键映射。紧急关闭：`Ctrl+Alt+Shift+F12`。

### 按键映射：`keymap.ini`

`keymap.ini` 把键盘和鼠标输入映射为虚拟 Xbox 手柄输入，每个状态使用一张独立的表。发布包里的 `keymap.ini` 直接使用仓库固定的默认配置 `advance_control/keymap.ini`，已经填好一套可直接使用的按键映射，可按自己的习惯继续修改；英文和中文模板仍作为干净的参考模板保留。

基本语法：

```ini
; 左侧 = 手柄按键（或摇杆方向）
; 右侧 = 键盘/鼠标键，多个键用逗号分隔，都映射到同一个按钮
[on_foot]
A = Space
B = Q, E          ; Q 和 E 都触发 B
X = Mouse1
DpadLeft = Tab

[aiming]
X = none          ; 瞄准时显式取消映射

[vehicle_land]
LT = S
RT = W

[radio]
RSUp = W          ; 电台状态下，摇杆占用的键优先于同键按钮
RSDown = S
```

需要重点了解：

- 左侧名称：`A B X Y LB RB LT RT LS RS View Menu DpadUp DpadDown DpadLeft DpadRight`，以及摇杆方向 `LSUp LSDown LSLeft LSRight RSUp RSDown RSLeft RSRight`。
- 右侧键名不区分大小写：`A–Z`、`0–9`、`F21`–`F24`（`F1`–`F20` 保留，不能绑定）、`Space`、`Enter`、`Tab`、`Esc`、`Backspace`、`Delete`、`Insert`、`Home`、`End`、`PageUp`、`PageDown`、`Up`、`Down`、`Left`、`Right`、`CapsLock`、`LShift`、`RShift`、`LCtrl`、`RCtrl`、`LAlt`、`RAlt`、`Mouse1`–`Mouse5`（左键、右键、中键、4、5）、`WheelUp`、`WheelDown`。`Shift`/`Ctrl`/`Alt` 不区分左右。完整列表见模板头部注释。
- 右侧留空 = 使用回退表的绑定；`none` = 在当前状态显式取消映射。摇杆方向写 `none` 时还会同时禁用全局 `[sticks]` 回退。
- `;` 开始注释，可以写在行尾。

状态段与回退规则：

| 段名 | 生效时机 | 回退到 |
|---|---|---|
| `[mouse]` | 鼠标视角设置 | — |
| `[analog]` | 扳机渐进设置 | — |
| `[sticks]` | 所有摇杆方向的全局默认值 | — |
| `[on_foot]` | 步行 | — |
| `[aiming]` | 瞄准 | `[on_foot]` |
| `[melee]` | 近战 | `[on_foot]` |
| `[vehicle_land]` | 地面载具 | — |
| `[vehicle_air]` | 飞行器 | — |
| `[bicycle]` | 自行车 | `[vehicle_land]` |
| `[swimming]` | 游泳与潜水 | `[on_foot]` |
| `[parachute]` | 跳伞 | `[on_foot]` |
| `[menu]` | 游戏菜单与暂停界面（不含 VISE 的 `F4` 菜单） | 按钮无回退；空摇杆方向使用 `[sticks]` |
| `[phone]` | 手机界面或手机拿在手上 | `[on_foot]` |
| `[radio]` | 电台操作/电台菜单（按住 `DpadLeft`） | 开电台前所处的状态（`DpadLeft` 保留基态映射，`View`/`Menu` 始终不映射） |

多个状态同时成立时按优先级取最高：`phone > menu > radio > parachute > swimming > bicycle > vehicle_air > vehicle_land > aiming > melee > on_foot`。在 `[radio]` 中，解析后的摇杆方向所占用的键优先于同键按钮绑定（`DpadLeft` 除外）。

鼠标视角与扳机：

- **鼠标转右摇杆**：在 `[mouse]` 设置 `RightStick = 1`。`Sensitivity` 为百分比（5–1000；100 约等于 20 像素/帧打满），`InvertY = 1` 反转上下视角。
- **原生 1:1 瞄准**：在 `[mouse]` 设置 `NativeAim = 1` 且 `RightStick = 0`，绕过摇杆量化，把鼠标位移直接加到游戏视角输入。用 `AimSensitivityX`、`AimSensitivityY` 调整灵敏度（默认 `0.0015` 弧度/计数，最小 `0.0001`，无上限）。不要同时打开 `RightStick = 1` 和 `NativeAim = 1`，否则鼠标会被计算两次。
- **扳机渐进**：在 `[analog]` 设置 `LT = 1` 和/或 `RT = 1`，按住时扳机从 0 渐压到满值；`RampMs`（默认 `250`）控制按下时间，`ReleaseMs`（默认 `120`）控制松开时间；设为 `0` 保持数字量的按满/松开。

插件约每秒检查一次 `keymap.ini` 的变化并自动重载，因此可以在游戏运行时直接调整绑定，也可以在游戏内菜单手动触发重载。如果文件里出现未知的按钮名或键名，整份文件会被拒绝加载，上一份有效映射继续生效。

要自定义按键提示图标，把 PNG 按对应键名放进 `advance_control/icon/`（例如 `W.png`、`Space.png`、`Mouse1.png`）。一个按钮绑定多个键时，图标取第一个键。发布包自带 92 张默认图标。

状态判定细节、电台/手机规则、诊断说明和完整参考见 [advance_control/README.md](advance_control/README.md)。

## 目录

| 路径 | 内容 |
|---|---|
| `advance_control/` | 插件自有源码、固定默认按键映射、中英双语按键映射模板、运行时图标、发布包默认配置、工具与完整说明 |
| `custom-plugins/player_state.hpp` | 玩家状态共享库（header-only） |
| `custom-plugins/third_party/minhook/` | MinHook x64 API 钩子（BSD-2-Clause，见其 `LICENSE.txt`） |
| `custom-plugins/CMakeLists.txt` | 独立构建脚本（目标 `advance_control_asi`） |
| `custom-plugins/` 下的构建输出 | `advance_control.asi` |
| `sdk/include/` | VISE 插件 ABI 头文件 |
| `core/include/vise/game_ui.hpp` | VISE GameUI 原生桥 ABI 头文件 |
| `tests/` | 离线单元测试（keymap、双语 keymap 模板、player_state、radio_guard、game_menu 含地图检测、gameui） |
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

离线测试覆盖：`keymap` 解析与热重载、英文/中文 keymap 模板完整性、`player_state` 分类与手机状态、`radio_guard` 菜单保护、`game_menu` 的 HUD Screen Table / Out-of-Play 标志 / MapInputHandler 地图判定读取（direct 和 fallback 两条路径），以及 `gameui` 状态 toast 的 `debug` 门控（`debug=0` 不发送、`debug=1` 发送并取消上一条；兼容 VISE 0.7.1 原地扩展的 v1 表：`size` 更大但版本仍为 1），`game_menu` 还验证 MapInputHandler 一更新就切 `[menu]`、不等 MapCam 控件可见，以及合成 View 上升沿的提前地图图标提示（武装、状态门控、真实地图 update/卸载时清除）。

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
build\package\plugins\advance_control\keymap.ini    # 固定默认映射（advance_control\keymap.ini）
build\package\plugins\advance_control\keymap.template.ini
build\package\plugins\advance_control\keymap.template-ZHC.ini
build\package\plugins\advance_control\icon\*.png    # 92 张运行时图标
```

插件按 `.asi` 所在目录解析数据目录：`advance_control.ini` 和 `.asi` 放在同一层，`keymap.ini`、中英模板和 `icon\` 放在同层的 `advance_control\` 文件夹。CI 会把上面的目录作为 `advance_control-package` artifact 上传；GitHub 的 artifact 本身就是 ZIP，下载后顶层就是 `plugins\`，直接解压到 VISE 运行器的 `plugins` 目录（或与现有 `plugins` 目录合并）即可。

## 持续集成

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) 在 `windows-latest` 上自动构建 `advance_control.asi`、编译并运行 `tests/` 下的 CTest、生成并校验发布包，最后把 ZIP 包作为 `advance_control-package` artifact 上传。推送匹配 `v*` 的标签时，还会发布一个 GitHub Release，并附带 `advance_control-<版本号>-windows-x64.zip`。

## 已知问题

- 部分任务可能无法用鼠标控制。例如清理船上污渍的任务中，1:1 鼠标控制（`NativeAim`）并不是通过钩住右摇杆实现的，所以只能使用右摇杆映射键（默认 `I`/`J`/`K`/`L`）来移动右摇杆，调整水枪的位置。

## 来源与许可

本仓库的插件源码及共享依赖从 [Shaun-Fong/VISE](https://github.com/Shaun-Fong/VISE) 的提交 `0c7295f`（advance_control 0.17.25）导入。

本仓库代码以 GNU General Public License v3.0（GPL-3.0）发布，见 [LICENSE](LICENSE)。MinHook 使用 BSD-2-Clause 许可证，见 [custom-plugins/third_party/minhook/LICENSE.txt](custom-plugins/third_party/minhook/LICENSE.txt)。

// 键映射模块的离线自测：解析、多键、状态切换、摇杆、热重载。
#include <windows.h>

#include <cstdio>
#include <cmath>
#include <string>

#include "../advance_control/keymap.hpp"

namespace {

bool g_down[256];

short __stdcall key_state(int vk) {
    if (vk < 0 || vk > 255) {
        return 0;
    }
    return g_down[vk] ? static_cast<short>(0x8000) : 0;
}

void show(const char* tag) {
    const ac_keymap::PadFrame frame = ac_keymap::frame();
    std::printf("%s buttons=0x%04X lt=%u rt=%u lx=%d ly=%d rx=%d ry=%d active=%d\n", tag,
                frame.buttons, frame.left_trigger, frame.right_trigger, frame.left_x,
                frame.left_y, frame.right_x, frame.right_y, frame.stick_active ? 1 : 0);
}

int g_failures = 0;

void check(const char* label, bool ok) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) {
        ++g_failures;
    }
}

bool write_text(const wchar_t* path, const char* text) {
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                              nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    const DWORD size = static_cast<DWORD>(std::char_traits<char>::length(text));
    const bool ok = WriteFile(file, text, size, &written, nullptr) != FALSE && written == size;
    CloseHandle(file);
    return ok;
}

}  // namespace

int main() {
    const wchar_t* ini = L"keymap_test.ini";
    const char* first =
        "; test\n"
        "[sticks]\n"
        "LSUp = W\n"
        "LSDown = S\n"
        "LSRight = D\n"
        "RSUp = I\n"
        "[on_foot]\n"
        "A = Space, Enter\n"
        "X = Mouse1\n"
        "LS = Shift\n"
        "LSLeft = A\n"
        "[vehicle_land]\n"
        "A = W\n"
        "B = E\n"
        "LT = Q\n"
        "RT = F24\n"
        "LSUp = Up\n"
        "LSDown = none\n"
        "RSDown = K\n"
        "[air]\n"
        "Y = Space\n";
    if (!write_text(ini, first)) {
        std::printf("FAIL write ini\n");
        return 1;
    }

    ac_keymap::set_key_state_fn(&key_state);
    ac_keymap::load(ini);
    check("ini loaded", ac_keymap::loaded());
    check("binding count counts every mapped key", ac_keymap::binding_count() == 16);
    const std::string load_log = ac_keymap::take_log();
    std::printf("load log: %s\n", load_log.c_str());

    ac_keymap::set_state(ac_keymap::State::OnFoot);
    g_down['W'] = true;
    ac_keymap::update();
    show("on_foot W");
    check("missing state stick falls back to global [sticks]",
          ac_keymap::frame().left_y == 32767);
    check("vehicle-only binding stays off on foot",
          (ac_keymap::frame().buttons & 0x1000) == 0);

    g_down[VK_SPACE] = true;
    ac_keymap::update();
    show("on_foot W+Space");
    check("multi-key binding hits A", (ac_keymap::frame().buttons & 0x1000) != 0);
    check("unmapped button stays clear", (ac_keymap::frame().buttons & 0x2000) == 0);

    g_down[VK_SPACE] = false;
    g_down[VK_RETURN] = true;
    ac_keymap::update();
    check("second key of the same binding hits A",
          (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_RETURN] = false;

    // 状态里的摇杆方向也按状态回退链继承：[aiming] 没写 LSLeft，沿用 [on_foot] 的 A。
    ac_keymap::set_state(ac_keymap::State::Aiming);
    g_down['A'] = true;
    ac_keymap::update();
    check("stick direction inherits through the state fallback chain",
          ac_keymap::frame().left_x == -32767);
    g_down['A'] = false;

    g_down['W'] = false;
    ac_keymap::set_state(ac_keymap::State::VehicleLand);
    ac_keymap::update();
    show("vehicle idle");
    check("state switch drops the on-foot binding",
          (ac_keymap::frame().buttons & 0x1000) == 0);

    g_down['W'] = true;
    ac_keymap::update();
    show("vehicle W");
    check("vehicle table binds A to W", (ac_keymap::frame().buttons & 0x1000) != 0);
    check("vehicle LSUp override leaves global W off the stick",
          ac_keymap::frame().left_y == 0);
    g_down['W'] = false;

    g_down[VK_UP] = true;
    ac_keymap::update();
    show("vehicle Up");
    check("vehicle LSUp override steers the stick", ac_keymap::frame().left_y == 32767);
    check("Up arrow does not trigger A in vehicle",
          (ac_keymap::frame().buttons & 0x1000) == 0);
    g_down[VK_UP] = false;

    g_down['S'] = true;
    ac_keymap::update();
    show("vehicle S");
    check("none disables the global stick fallback", ac_keymap::frame().left_y == 0);
    g_down['S'] = false;

    g_down['K'] = true;
    ac_keymap::update();
    check("vehicle RSDown override steers the right stick",
          ac_keymap::frame().right_y == -32767);
    g_down['K'] = false;

    g_down['E'] = true;
    g_down[VK_F24] = true;
    ac_keymap::update();
    show("vehicle E+F24");
    check("B follows the vehicle table", (ac_keymap::frame().buttons & 0x2000) != 0);
    check("F24 maps to RT", ac_keymap::frame().right_trigger == 255);
    g_down['E'] = false;
    g_down[VK_F24] = false;

    ac_keymap::set_state(ac_keymap::State::VehicleAir);
    g_down[VK_SPACE] = true;
    ac_keymap::update();
    check("air table binds Y to Space", (ac_keymap::frame().buttons & 0x8000) != 0);
    g_down[VK_SPACE] = false;

    // 热重载：改文件后 force_reload 应该读进新表（A 改成 Q）。
    const char* second =
        "[on_foot]\n"
        "A = Q\n";
    if (!write_text(ini, second)) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    check("hot reload keeps the loader alive", ac_keymap::loaded());
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    g_down['Q'] = true;
    g_down[VK_SPACE] = true;
    ac_keymap::update();
    show("after reload Q+Space");
    check("reloaded table binds A to Q", (ac_keymap::frame().buttons & 0x1000) != 0);
    check("old binding dropped after reload", ac_keymap::frame().left_y != 32767);

    // 坏文件：语法不认识时保留旧表。
    if (!write_text(ini, "[on_foot]\nA = ???\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    g_down['Q'] = true;
    g_down[VK_SPACE] = false;
    ac_keymap::update();
    show("after bad reload");
    check("bad file keeps the previous table", (ac_keymap::frame().buttons & 0x1000) != 0);

    // 缺省状态回退：自行车借用 [vehicle_land]，降落伞借用 [on_foot]。
    if (!write_text(ini, "[on_foot]\nA = Space\n[vehicle_land]\nB = Space\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    g_down[VK_SPACE] = true;
    ac_keymap::set_state(ac_keymap::State::Bicycle);
    ac_keymap::update();
    check("missing bicycle table falls back to vehicle_land",
          (ac_keymap::frame().buttons & 0x2000) != 0);
    ac_keymap::set_state(ac_keymap::State::Parachute);
    ac_keymap::update();
    check("missing parachute table falls back to on_foot",
          (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_SPACE] = false;

    // 滚轮：WheelUp / WheelDown 作为鼠标侧的键。
    if (!write_text(ini, "[on_foot]\nA = WheelUp\nB = WheelDown\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    ac_keymap::feed_wheel(-120);
    ac_keymap::update();
    show("wheel down");
    check("wheel down maps to B",
          (ac_keymap::frame().buttons & 0x2000) != 0 && (ac_keymap::frame().buttons & 0x1000) == 0);
    ac_keymap::feed_wheel(120);
    ac_keymap::update();
    show("wheel up");
    check("wheel up maps to A", (ac_keymap::frame().buttons & 0x1000) != 0);

    // [mouse]：鼠标位移 → 右摇杆（正 X = 右，正 Y = 上，所以要取反）。
    if (!write_text(ini, "[mouse]\nRightStick=1\nSensitivity=100\nInvertY=0\n[on_foot]\nA = Space\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    ac_keymap::feed_mouse(10, 0);
    ac_keymap::update();
    check("mouse right deflects right stick", ac_keymap::frame().right_x > 0);
    ac_keymap::feed_mouse(0, 10);
    ac_keymap::update();
    check("mouse down goes to negative right_y", ac_keymap::frame().right_y < 0);
    ac_keymap::feed_mouse(-5, 0);
    ac_keymap::update();
    check("mouse left deflects right stick left", ac_keymap::frame().right_x < 0);

    // [mouse] NativeAim：水平 / 垂直灵敏度分开；旧的 AimSensitivity 仍同时设置两侧。
    if (!write_text(ini, "[mouse]\nNativeAim=1\nAimSensitivityX=0.004\nAimSensitivityY=0.001\n"
                          "[on_foot]\nA = Space\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    check("native aim enabled", ac_keymap::native_aim());
    check("aim sensitivity split X/Y",
          std::fabs(ac_keymap::aim_sensitivity_x() - 0.004f) < 1e-6f &&
              std::fabs(ac_keymap::aim_sensitivity_y() - 0.001f) < 1e-6f);
    if (!write_text(ini, "[mouse]\nNativeAim=1\nAimSensitivity=0.002\n[on_foot]\nA = Space\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    check("plain AimSensitivity sets both sides",
          std::fabs(ac_keymap::aim_sensitivity_x() - 0.002f) < 1e-6f &&
              std::fabs(ac_keymap::aim_sensitivity_y() - 0.002f) < 1e-6f);

    // 左右 Shift / Ctrl / Alt 都认（带空格也行），整份文件能加载。
    if (!write_text(ini, "[on_foot]\nA = Left Shift, Right Shift, Left Ctrl, Right Control, RAlt\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    check("left/right modifier names parse", ac_keymap::loaded());

    // [menu]：菜单状态用自己的表；启动器菜单认回车，所以 A = Enter。
    if (!write_text(ini, "[on_foot]\nA = Space\n[menu]\nA = Enter\nB = Esc\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    check("menu state name", std::string(ac_keymap::state_name(ac_keymap::State::Menu)) == "菜单");
    ac_keymap::set_state(ac_keymap::State::Menu);
    g_down[VK_RETURN] = true;
    ac_keymap::update();
    check("menu table maps Enter to A", (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_RETURN] = false;
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    ac_keymap::update();
    check("menu table does not leak into on_foot", (ac_keymap::frame().buttons & 0x1000) == 0);

    // [phone]：手机拿在手上时切到自己的表；B = Backspace 用来收起手机。
    // 这张表不回退，所以手机里没写的键不能把步行表的键带进来。
    if (!write_text(ini, "[on_foot]\nA = Space\nB = LCtrl\n[phone]\nB = Back\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    check("phone state name",
          std::string(ac_keymap::state_name(ac_keymap::State::Phone)) == "手机");
    ac_keymap::set_state(ac_keymap::State::Phone);
    g_down[VK_BACK] = true;
    ac_keymap::update();
    check("phone table maps Backspace to B", (ac_keymap::frame().buttons & 0x2000) != 0);
    g_down[VK_BACK] = false;
    g_down[VK_SPACE] = true;
    ac_keymap::update();
    check("phone table inherits A from on_foot", (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_SPACE] = false;
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    g_down[VK_BACK] = true;
    ac_keymap::update();
    check("phone binding does not leak into on_foot",
          (ac_keymap::frame().buttons & 0x2000) == 0);
    g_down[VK_BACK] = false;
    if (!write_text(ini, "[on_foot]\nA = Space\nB = LCtrl\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::Phone);
    g_down[VK_SPACE] = true;
    ac_keymap::update();
    check("phone without its own section falls back to on_foot",
          (ac_keymap::frame().buttons & 0x1000) != 0);
    check("phone without its own section does not bind Backspace",
          (ac_keymap::frame().buttons & 0x2000) == 0);
    g_down[VK_SPACE] = false;
    ac_keymap::update();

    // [radio]：按住 DpadLeft 打开的电台菜单。DpadLeft 继续沿用进入前基态，
    // 其它按钮本表写了就覆盖、没写继续继承；View/Menu 永远不映射。
    if (!write_text(ini,
                    "[on_foot]\nA = Space\nB = LCtrl\nDpadLeft = F\nView = G\nMenu = H\nLSUp = W\n"
                    "[vehicle_land]\nA = W\nDpadLeft = T\nLSUp = S\n"
                    "[radio]\nLB = Q\nRB = E\nRSUp = NumPad8\nRSDown = NumPad2\nRSLeft = NumPad4\nRSRight = NumPad6\nDpadLeft = Z\nView = V\nMenu = P\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    check("radio state name",
          std::string(ac_keymap::state_name(ac_keymap::State::Radio)) == "电台");
    check("radio state key", std::string(ac_keymap::state_key(ac_keymap::State::Radio)) == "radio");
    ac_keymap::set_radio_base_state(ac_keymap::State::OnFoot);
    check("radio base state round-trips",
          ac_keymap::radio_base_state() == ac_keymap::State::OnFoot);
    ac_keymap::set_radio_base_state(ac_keymap::State::Radio);
    check("radio base rejects radio itself",
          ac_keymap::radio_base_state() == ac_keymap::State::OnFoot);
    ac_keymap::set_state(ac_keymap::State::Radio);
    g_down['Q'] = true;
    g_down['E'] = true;
    ac_keymap::update();
    check("radio table maps LB and RB",
          (ac_keymap::frame().buttons & 0x0100) != 0 &&
              (ac_keymap::frame().buttons & 0x0200) != 0);
    g_down['Q'] = false;
    g_down['E'] = false;
    g_down[VK_SPACE] = true;
    ac_keymap::update();
    check("radio inherits A from its base table", (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_SPACE] = false;
    // 电台表里写 DpadLeft 也必须被忽略：永远从基态解析。
    g_down['Z'] = true;
    ac_keymap::update();
    check("radio ignores DpadLeft override in [radio]",
          (ac_keymap::frame().buttons & 0x0004) == 0 &&
              !ac_keymap::sampled_button_down(ac_keymap::kDpadLeft));
    g_down['Z'] = false;
    g_down['F'] = true;
    ac_keymap::update();
    check("radio DpadLeft follows the base table",
          (ac_keymap::frame().buttons & 0x0004) != 0 &&
              ac_keymap::sampled_button_down(ac_keymap::kDpadLeft));
    g_down['F'] = false;
    // View/Menu 在电台里始终没有映射，基态和 [radio] 里写了也不生效。
    g_down['V'] = true;
    ac_keymap::update();
    check("radio never maps View from [radio]", (ac_keymap::frame().buttons & 0x0020) == 0);
    g_down['V'] = false;
    g_down['G'] = true;
    ac_keymap::update();
    check("radio never inherits View", (ac_keymap::frame().buttons & 0x0020) == 0);
    g_down['G'] = false;
    g_down['P'] = true;
    ac_keymap::update();
    check("radio never maps Menu from [radio]", (ac_keymap::frame().buttons & 0x0010) == 0);
    g_down['P'] = false;
    g_down['H'] = true;
    ac_keymap::update();
    check("radio never inherits Menu", (ac_keymap::frame().buttons & 0x0010) == 0);
    g_down['H'] = false;

    // [radio] 的右摇杆方向必须覆盖基态/全局 [sticks]，不能反被它们盖住。
    g_down[VK_NUMPAD8] = true;
    ac_keymap::update();
    check("radio RSUp override wins over fallback", ac_keymap::frame().right_y == 32767);
    g_down[VK_NUMPAD8] = false;

    // 基态换成载具后，DpadLeft/A/摇杆都从载具表继承，不再跟随步行表。
    ac_keymap::set_radio_base_state(ac_keymap::State::VehicleLand);
    g_down['T'] = true;
    ac_keymap::update();
    check("radio DpadLeft follows a vehicle base",
          (ac_keymap::frame().buttons & 0x0004) != 0);
    g_down['T'] = false;
    g_down['W'] = true;
    ac_keymap::update();
    check("radio inherits A from a vehicle base",
          (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down['W'] = false;
    g_down['S'] = true;
    ac_keymap::update();
    check("radio stick inherits from a vehicle base", ac_keymap::frame().left_y == 32767);
    g_down['S'] = false;
    ac_keymap::update();
    std::string radio_label;
    check("radio icon key for DpadLeft follows the base",
          ac_keymap::first_key_for_button_in_state(static_cast<int>(ac_keymap::State::Radio),
                                                    ac_keymap::kDpadLeft, radio_label) &&
              radio_label == "T");
    check("radio has no View binding for icons",
          !ac_keymap::first_key_for_button_in_state(static_cast<int>(ac_keymap::State::Radio),
                                                    ac_keymap::kView, radio_label));
    const std::string radio_desc = ac_keymap::describe();
    check("radio describe shows state and base",
          radio_desc.find("state=radio (电台)") != std::string::npos &&
              radio_desc.find("radio_base=vehicle_land") != std::string::npos);
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    ac_keymap::set_radio_base_state(ac_keymap::State::OnFoot);

    // 0.17.24：电台状态下摇杆方向占用的键优先，不再触发同键按钮（DpadLeft 例外，
    // 它要继续充当电台的按住键）。W/S 同时继承为 RT/LT 时不能两边一起触发。
    if (!write_text(ini,
                    "[vehicle_land]\nA = W\nB = E\nDpadLeft = F\nRT = W\nLT = S\n"
                    "[radio]\nRSUp = W\nRSDown = S\nRSLeft = F\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_radio_base_state(ac_keymap::State::VehicleLand);
    ac_keymap::set_state(ac_keymap::State::Radio);
    g_down['W'] = true;
    ac_keymap::update();
    check("radio stick key wins over inherited RT",
          ac_keymap::frame().right_y == 32767 && ac_keymap::frame().right_trigger == 0);
    check("radio stick key suppresses its other button (A)",
          (ac_keymap::frame().buttons & 0x1000) == 0);
    g_down['W'] = false;
    g_down['S'] = true;
    ac_keymap::update();
    check("radio stick key wins over inherited LT",
          ac_keymap::frame().right_y == -32767 && ac_keymap::frame().left_trigger == 0);
    g_down['S'] = false;
    g_down['E'] = true;
    ac_keymap::update();
    check("radio still maps keys not claimed by sticks",
          (ac_keymap::frame().buttons & 0x2000) != 0);
    g_down['E'] = false;
    g_down['F'] = true;
    ac_keymap::update();
    check("radio DpadLeft stays usable when also mapped as a stick key",
          (ac_keymap::frame().buttons & 0x0004) != 0 &&
              ac_keymap::sampled_button_down(ac_keymap::kDpadLeft));
    check("radio F still drives RSLeft", ac_keymap::frame().right_x == -32767);
    g_down['F'] = false;
    std::string effective_label;
    check("radio icon key skips the stick-claimed trigger key",
          !ac_keymap::first_key_for_button_in_state(static_cast<int>(ac_keymap::State::Radio),
                                                    ac_keymap::kRightTrigger, effective_label));
    check("radio icon key keeps the non-claimed B key",
          ac_keymap::first_key_for_button_in_state(static_cast<int>(ac_keymap::State::Radio),
                                                   ac_keymap::kB, effective_label) &&
              effective_label == "E");
    const std::string radio_stick_desc = ac_keymap::describe();
    check("radio describe marks the stick-claimed trigger key",
          radio_stick_desc.find("(摇杆占用)") != std::string::npos);
    ac_keymap::update();
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    ac_keymap::set_radio_base_state(ac_keymap::State::OnFoot);
    // 下面的 F1 测试依赖上一次成功加载的表仍有 A = Space，不能继承上面这份配置。
    if (!write_text(ini, "[on_foot]\nA = Space\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();

    // F1-F20 预留给其它操作，解析时直接拒绝；F21-F24 仍可正常绑定。
    if (!write_text(ini, "[on_foot]\nA = F1\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    const std::string reserved_log = ac_keymap::take_log();
    check("F1-F20 binding is rejected", reserved_log.find("保留键") != std::string::npos);
    check("rejected F1 file keeps the previous table", ac_keymap::loaded());
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    g_down[VK_SPACE] = true;
    ac_keymap::update();
    check("previous table still works after F1 is rejected",
          (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_SPACE] = false;

    if (!write_text(ini, "[on_foot]\nA = F21\nB = F24\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    g_down[VK_F21] = true;
    g_down[VK_F24] = true;
    ac_keymap::update();
    check("F21-F24 remain bindable",
          (ac_keymap::frame().buttons & 0x1000) != 0 &&
              (ac_keymap::frame().buttons & 0x2000) != 0);
    g_down[VK_F21] = false;
    g_down[VK_F24] = false;

    // [analog]：LT 逐渐压满，没开的 RT 仍按数字量瞬间满值。
    if (!write_text(ini, "[analog]\nLT=1\nRT=0\nRampMs=200\n[on_foot]\nLT = Q\nRT = E\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    g_down['Q'] = true;
    g_down['E'] = true;
    ac_keymap::update();
    Sleep(60);
    ac_keymap::update();
    check("analog LT ramps instead of snapping", ac_keymap::frame().left_trigger > 0 &&
                                                     ac_keymap::frame().left_trigger < 255);
    check("digital RT snaps to 255", ac_keymap::frame().right_trigger == 255);
    g_down['Q'] = false;
    g_down['E'] = false;

    // 按住扳机时游戏会切到 [aiming]；那张表没写 LT 也要保持按下（否则会一按一放地跳）。
    if (!write_text(ini, "[on_foot]\nLT = Q\n[aiming]\nA = Space\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    g_down['Q'] = true;
    ac_keymap::update();
    check("held trigger fires on foot", ac_keymap::frame().left_trigger == 255);
    ac_keymap::set_state(ac_keymap::State::Aiming);
    ac_keymap::update();
    check("unbound trigger inherits from the fallback table",
          ac_keymap::frame().left_trigger == 255);
    g_down['Q'] = false;
    ac_keymap::update();
    check("released trigger stays released after the state switch",
          ac_keymap::frame().left_trigger == 0);

    // 状态表是“逐键覆盖”：只写一部分按钮时，没写的按钮从回退表继承。
    // 以前整张表替换，按 R 打出近战（X = 近战）以后蹲下、手电就一起失灵。
    if (!write_text(ini, "[on_foot]\nA = Space\nB = LCtrl\n[melee]\nX = Mouse1\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::Melee);
    g_down[VK_SPACE] = true;
    ac_keymap::update();
    check("partial melee table inherits A from on_foot",
          (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_SPACE] = false;
    g_down[VK_LCONTROL] = true;
    ac_keymap::update();
    check("partial melee table inherits B from on_foot",
          (ac_keymap::frame().buttons & 0x2000) != 0);
    g_down[VK_LCONTROL] = false;

    // “= none”显式关掉这条继承，而且只影响它自己那个状态。
    if (!write_text(ini, "[on_foot]\nA = Space\n[melee]\nA = none\nX = Mouse1\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::Melee);
    g_down[VK_SPACE] = true;
    ac_keymap::update();
    check("none disables an inherited binding", (ac_keymap::frame().buttons & 0x1000) == 0);
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    ac_keymap::update();
    check("none only applies to its own state", (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_SPACE] = false;

    // [menu] 不回退：菜单表里没写的按钮在菜单里就是没有，不把游戏里的键带进来。
    if (!write_text(ini, "[on_foot]\nA = Space\nY = F\n[menu]\nA = Enter\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::Menu);
    g_down['F'] = true;
    ac_keymap::update();
    check("menu table does not inherit on_foot buttons",
          (ac_keymap::frame().buttons & 0x8000) == 0);
    g_down['F'] = false;

    // frame() 自己会补采样：不调用 update()，按下后超过 2ms 也必须立刻反映出来。
    // 游戏每帧读手柄（实测 200+ 次/秒），tick 频率低时只靠 tick 采样会把两次采样
    // 之间的快速点按整段丢掉，表现就是一按一放。
    ac_keymap::set_state(ac_keymap::State::Aiming);
    ac_keymap::update();
    g_down[VK_SPACE] = true;
    Sleep(5);
    check("frame refreshes itself for a fresh press",
          (ac_keymap::frame().buttons & 0x1000) != 0);
    g_down[VK_SPACE] = false;
    Sleep(5);
    check("frame refreshes itself for a release", (ac_keymap::frame().buttons & 0x1000) == 0);

    // 按住一个键时输出必须一直保持按下，不能隔几次读取就断一下。
    if (!write_text(ini, "[on_foot]\nX = R\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    ac_keymap::update();
    g_down['R'] = true;
    unsigned changes = 0;
    std::uint16_t previous = ac_keymap::frame().buttons;
    bool constant = true;
    for (int i = 0; i < 200; ++i) {
        Sleep(2);
        const std::uint16_t current = ac_keymap::frame().buttons;
        if (current != previous) {
            ++changes;
            previous = current;
        }
        if ((current & 0x4000) == 0) {  // X = XINPUT_GAMEPAD_X
            constant = false;
        }
    }
    check("held key produces exactly one edge", changes == 1);
    check("held key stays down between reads", constant);
    g_down['R'] = false;

    // 图标替换：一个按钮绑了多个键时，图标只认第一条绑定（X = R, F -> R）。
    if (!write_text(ini, "[on_foot]\nX = R, F\nA = Space\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    std::string label;
    check("first bound key of X is R",
          ac_keymap::first_key_for_button(ac_keymap::kX, label) && label == "R");
    check("first bound key of A is Space",
          ac_keymap::first_key_for_button(ac_keymap::kA, label) && label == "Space");
    check("button name for X is X", ac_keymap::button_name(ac_keymap::kX) == "X");
    check("unbound button has no icon key",
          !ac_keymap::first_key_for_button(ac_keymap::kY, label));

    // 图标按键要跟着当前状态走：[menu] 下 A 用 Enter，不是 on_foot 的 Space。
    if (!write_text(ini, "[on_foot]\nA = Space\nB = LCtrl\nX = R, F\n[menu]\nA = Enter\nB = Backspace\n")) {
        std::printf("FAIL rewrite ini\n");
        return 1;
    }
    ac_keymap::force_reload();
    check("menu state icon key for A is Enter",
          ac_keymap::first_key_for_button_in_state(static_cast<int>(ac_keymap::State::Menu),
                                                   ac_keymap::kA, label) &&
              label == "Enter");
    check("menu state icon key for B is Backspace",
          ac_keymap::first_key_for_button_in_state(static_cast<int>(ac_keymap::State::Menu),
                                                   ac_keymap::kB, label) &&
              label == "Backspace");
    check("on_foot state icon key for A is Space",
          ac_keymap::first_key_for_button_in_state(static_cast<int>(ac_keymap::State::OnFoot),
                                                   ac_keymap::kA, label) &&
              label == "Space");
    check("menu state does not inherit on_foot bindings",
          !ac_keymap::first_key_for_button_in_state(static_cast<int>(ac_keymap::State::Menu),
                                                    ac_keymap::kX, label));
    ac_keymap::set_state(ac_keymap::State::Menu);
    check("first_key_for_button follows the active state",
          ac_keymap::first_key_for_button(ac_keymap::kA, label) && label == "Enter");
    ac_keymap::set_state(ac_keymap::State::OnFoot);

    // 图标编号来自游戏的 input_icons.gfx，不是 XInput 顺序：
    // A=30 B=31 X=32 Y=33 LB=34 LT=35 RB=36 RT=37 Menu=38 View=39，L3=16 R3=25，十字 4/5/6/7。
    check("icon 30 is A", ac_keymap::icon_index_to_button(30) == ac_keymap::kA);
    check("icon 31 is B", ac_keymap::icon_index_to_button(31) == ac_keymap::kB);
    check("icon 32 is X", ac_keymap::icon_index_to_button(32) == ac_keymap::kX);
    check("icon 33 is Y", ac_keymap::icon_index_to_button(33) == ac_keymap::kY);
    check("icon 34 is LB", ac_keymap::icon_index_to_button(34) == ac_keymap::kLeftShoulder);
    check("icon 35 is LT", ac_keymap::icon_index_to_button(35) == ac_keymap::kLeftTrigger);
    check("icon 36 is RB", ac_keymap::icon_index_to_button(36) == ac_keymap::kRightShoulder);
    check("icon 37 is RT", ac_keymap::icon_index_to_button(37) == ac_keymap::kRightTrigger);
    check("icon 38 is Menu", ac_keymap::icon_index_to_button(38) == ac_keymap::kMenu);
    check("icon 39 is View", ac_keymap::icon_index_to_button(39) == ac_keymap::kView);
    check("icon 16 is LS", ac_keymap::icon_index_to_button(16) == ac_keymap::kLeftThumb);
    check("icon 25 is RS", ac_keymap::icon_index_to_button(25) == ac_keymap::kRightThumb);
    check("icon 4 is DpadUp", ac_keymap::icon_index_to_button(4) == ac_keymap::kDpadUp);
    check("icon 7 is DpadRight", ac_keymap::icon_index_to_button(7) == ac_keymap::kDpadRight);
    check("icon 9 has no single button", ac_keymap::icon_index_to_button(9) < 0);
    check("icon 1 has no button", ac_keymap::icon_index_to_button(1) < 0);

    // 映射状态段名（toast 前缀）；手机锁定复用 [phone]，电台菜单单独一张 [radio]。
    check("state count stays eleven", ac_keymap::kStateCount == 11);
    check("state key for on_foot is on_foot",
          std::string(ac_keymap::state_key(ac_keymap::State::OnFoot)) == "on_foot");
    check("state key for menu is menu",
          std::string(ac_keymap::state_key(ac_keymap::State::Menu)) == "menu");
    check("state key for phone is phone",
          std::string(ac_keymap::state_key(ac_keymap::State::Phone)) == "phone");
    check("state key for radio is radio",
          std::string(ac_keymap::state_key(ac_keymap::State::Radio)) == "radio");
    check("state key for invalid state is unknown",
          std::string(ac_keymap::state_key(static_cast<ac_keymap::State>(-1))) == "unknown");
    check("state key beyond count is unknown",
          std::string(ac_keymap::state_key(static_cast<ac_keymap::State>(ac_keymap::kStateCount))) ==
              "unknown");

    std::printf("%s (%d failure(s))\n", g_failures == 0 ? "ALL PASS" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}

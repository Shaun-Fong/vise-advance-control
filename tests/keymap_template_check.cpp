// 检查仓库里的 keymap.template.ini 能不能被解析器完整接受（避免给用户一份加载失败的模板）。
#include <windows.h>

#include <cstdio>

#include "../advance_control/keymap.hpp"

namespace {

bool g_down[256];

short __stdcall key_state(int vk) {
    if (vk < 0 || vk > 255) {
        return 0;
    }
    return g_down[vk] ? static_cast<short>(0x8000) : 0;
}

}  // namespace

int wmain() {
    ac_keymap::set_key_state_fn(key_state);
    const bool loaded = ac_keymap::load(L"advance_control\\keymap.template.ini");
    std::printf("loaded=%d count=%zu log=%s\n", loaded ? 1 : 0, ac_keymap::binding_count(),
                ac_keymap::take_log().c_str());
    if (!loaded) {
        return 1;
    }

    ac_keymap::set_state(ac_keymap::State::Menu);
    g_down[VK_RETURN] = true;
    ac_keymap::update();
    const bool a = (ac_keymap::frame().buttons & 0x1000) != 0;
    g_down[VK_RETURN] = false;

    g_down[VK_UP] = true;
    ac_keymap::update();
    const bool up = (ac_keymap::frame().buttons & 0x0001) != 0;
    g_down[VK_UP] = false;

    // [phone] 的默认 B = Back：手机锁定复用 [phone] 时，退出键应为 Backspace、不是 on_foot 的 LCtrl。
    ac_keymap::set_state(ac_keymap::State::Phone);
    g_down[VK_BACK] = true;
    ac_keymap::update();
    const bool phone_exit = (ac_keymap::frame().buttons & 0x2000) != 0;
    g_down[VK_BACK] = false;
    ac_keymap::set_state(ac_keymap::State::OnFoot);

    std::printf("menu A(Enter)=%d DpadUp(Up)=%d phone B(Backspace)=%d state=%s\n", a ? 1 : 0,
                up ? 1 : 0, phone_exit ? 1 : 0, ac_keymap::state_name(ac_keymap::state()));
    return (a && up && phone_exit) ? 0 : 1;
}

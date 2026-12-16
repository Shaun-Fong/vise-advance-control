// Check the shipped keymap templates (English/Chinese) and the fixed default keymap.
#include <windows.h>

#include <cstddef>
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

void reset_keys() {
    for (bool& down : g_down) {
        down = false;
    }
}

struct TemplateResult {
    bool ok = false;
    std::size_t bindings = 0;
};

TemplateResult check_template(const wchar_t* path, const char* label) {
    reset_keys();
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    const bool loaded = ac_keymap::load(path);
    const std::size_t bindings = ac_keymap::binding_count();
    std::printf("%s: loaded=%d count=%zu log=%s\n", label, loaded ? 1 : 0, bindings,
                ac_keymap::take_log().c_str());
    if (!loaded) {
        return {};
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

    // [phone] defaults B = Back: the phone exit key must be Backspace, not the on_foot LCtrl mapping.
    ac_keymap::set_state(ac_keymap::State::Phone);
    g_down[VK_BACK] = true;
    ac_keymap::update();
    const bool phone_exit = (ac_keymap::frame().buttons & 0x2000) != 0;
    g_down[VK_BACK] = false;
    ac_keymap::set_state(ac_keymap::State::OnFoot);

    std::printf("%s: menu A(Enter)=%d DpadUp(Up)=%d phone B(Backspace)=%d\n", label, a ? 1 : 0,
                up ? 1 : 0, phone_exit ? 1 : 0);
    return {a && up && phone_exit, bindings};
}

}  // namespace

int wmain() {
    ac_keymap::set_key_state_fn(key_state);
    const TemplateResult english = check_template(L"advance_control\\keymap.template.ini", "english");
    const TemplateResult chinese =
        check_template(L"advance_control\\keymap.template-ZHC.ini", "chinese");
    const TemplateResult shipped = check_template(L"advance_control\\keymap.ini", "default");
    const bool same_bindings = english.bindings == chinese.bindings;
    std::printf("bindings english=%zu chinese=%zu same=%d\n", english.bindings, chinese.bindings,
                same_bindings ? 1 : 0);
    return (english.ok && chinese.ok && shipped.ok && same_bindings) ? 0 : 1;
}

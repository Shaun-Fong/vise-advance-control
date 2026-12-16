#include "advance_control/ac_radio_guard.hpp"

#include <cstdio>

namespace {

int g_failures = 0;

void check(const char* what, bool ok) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) {
        ++g_failures;
    }
}

}  // namespace

int main() {
    using namespace ac_radio_guard;

    check("not radio: guard inactive even if menu hidden", !active(false, false));
    check("not radio: guard inactive if menu visible", !active(false, true));
    check("radio + hidden menu: guard active", active(true, false));
    check("radio + visible menu: guard inactive for menu navigation", !active(true, true));

    check("SDL blocks left shoulder while radio menu hidden", block_sdl_button(9, true, false));
    check("SDL blocks right shoulder while radio menu hidden", block_sdl_button(10, true, false));
    check("SDL leaves other buttons alone", !block_sdl_button(8, true, false));
    check("SDL does not block outside radio", !block_sdl_button(9, false, false));
    check("SDL does not block once menu visible", !block_sdl_button(9, true, true));

    check("XInput clears both shoulders", clear_xinput_shoulders(0x0300) == 0x0000);
    check("XInput clears shoulders but keeps other buttons",
          clear_xinput_shoulders(0xFFFF) == 0xFCFF);
    check("XInput keeps DpadLeft after the shoulder bits are cleared",
          (clear_xinput_shoulders(0x0104) & 0x0300) == 0 &&
              (clear_xinput_shoulders(0x0104) & 0x0004) != 0);

    std::printf("%s (%d failure(s))\n", g_failures == 0 ? "ALL PASS" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}

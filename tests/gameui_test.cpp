// 0.17.26 回归：玩家状态 toast 只在 advance_control.ini 的 debug=1 时发送。
//
// ac_gameui.cpp 的 GameUI 桥和状态缓存都在文件内匿名命名空间；这里直接包含
// 该实现翻译单元，用最小桩替换日志/内存读取并注入假 GameUI 表，不改变插件
// 对外 API，也不需要真实 vise_core.dll。

#include "../advance_control/ac_gameui.cpp"

#include <cstdio>
#include <cstring>
#include <string>

Runtime g_rt;

bool read_guarded(const void*, void*, std::size_t) noexcept {
    return false;
}

void log(const char*, ...) {}

namespace {

int g_show_calls = 0;
int g_cancel_calls = 0;
std::uint32_t g_last_cancelled = 0;
std::string g_last_title;
std::string g_last_body;
std::uint32_t g_next_message_id = 100;

vise_status_t VISE_CALL fake_notice_show(
    void*, int32_t kind, const char* title, const char* body, std::uint64_t, float,
    const char* const*, std::uint32_t, std::uint32_t* out_id) {
    if (kind != VISE_GAMEUI_NOTICE_TOAST) {
        return VISE_ERR_INVALID_ARG;
    }
    ++g_show_calls;
    g_last_title = title != nullptr ? title : "";
    g_last_body = body != nullptr ? body : "";
    if (out_id != nullptr) {
        *out_id = g_next_message_id++;
    }
    return VISE_OK;
}

vise_status_t VISE_CALL fake_notice_cancel(void*, std::uint32_t id) {
    ++g_cancel_calls;
    g_last_cancelled = id;
    return VISE_OK;
}

int g_failures = 0;

void check(bool ok, const char* name) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) {
        ++g_failures;
    }
}

}  // namespace

int main() {
    vise_gameui_api_v1 fake_api{};
    fake_api.size = sizeof(fake_api);
    fake_api.version = VISE_GAMEUI_API_VERSION;
    fake_api.available = 1;
    fake_api.notice_show = &fake_notice_show;
    fake_api.notice_cancel = &fake_notice_cancel;
    g_gameui_api.store(&fake_api, std::memory_order_release);

    // debug=0：状态文字照常跟踪，但一个 toast 都不能发。
    g_rt.debug.store(false, std::memory_order_relaxed);
    gameui_note_state_text("on_foot", "步行");
    gameui_note_state_text("on_foot", "步行 冲刺");
    check(g_show_calls == 0, "debug=0 suppresses state toast");
    check(gameui_diag_text().find("toasts=0") != std::string::npos,
          "debug=0 keeps toast counter at zero");

    // debug=1：恢复原有行为，首条变化发送并取消上一条。
    g_rt.debug.store(true, std::memory_order_relaxed);
    gameui_note_state_text("on_foot", "步行 瞄准");
    check(g_show_calls == 1, "debug=1 sends changed state toast");
    check(g_last_title == "[on_foot] 状态：步行 瞄准" && g_last_body.empty(),
          "toast title includes mapping key and state");
    gameui_note_state_text("on_foot", "步行 瞄准");
    check(g_show_calls == 1, "unchanged state text does not resend");
    gameui_note_state_text("menu", "步行 瞄准");
    check(g_show_calls == 2, "mapping change sends new toast");
    check(g_cancel_calls == 1 && g_last_cancelled == 100,
          "new state toast cancels previous id");

    // 重新关闭 debug：后续状态变化不再发送。
    g_rt.debug.store(false, std::memory_order_relaxed);
    gameui_note_state_text("on_foot", "步行 冲刺");
    check(g_show_calls == 2, "debug=0 again suppresses later toast");
    const std::string diag = gameui_diag_text();
    check(diag.find("toasts=2") != std::string::npos &&
              diag.find("fails=0") != std::string::npos,
          "diagnostics count only the two debug=1 toasts");

    std::printf("%s (%d failure(s))\n",
                g_failures == 0 ? "ALL PASS" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}

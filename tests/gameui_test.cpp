// 0.17.26 回归：玩家状态 toast 只在 advance_control.ini 的 debug=1 时发送。
// 0.17.28 回归：VISE v1 GameUI 表在结构尾部追加字段后，桥仍能定位并校验。
//
// ac_gameui.cpp 的 GameUI 桥和状态缓存都在文件内匿名命名空间；这里直接包含
// 该实现翻译单元，用最小桩替换日志/内存读取并注入假 GameUI 表，不改变插件
// 对外 API，也不需要真实 vise_core.dll。

#include "../advance_control/ac_gameui.cpp"

#include <cstdio>
#include <cstring>
#include <string>

Runtime g_rt;

bool read_guarded(const void* source, void* destination, std::size_t size) noexcept {
    __try {
        std::memcpy(destination, source, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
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

    // VISE 0.7.1 扩大了 vise_gameui_api_v1，但版本号仍是 1。模拟一个尾部追加
    // 字段的表，确认扫描（size 预筛）和校验（validate_candidate）都不再要求
    // size 与插件本地头文件完全相等。打桩的 core 内存段包含可读写数据段和
    // 可执行代码段，函数指针只要落在可执行段即可通过校验。
    struct ExtendedGameUiApi {
        vise_gameui_api_v1 api;
        std::uint8_t appended[128];
    };
    static_assert(sizeof(ExtendedGameUiApi) > sizeof(vise_gameui_api_v1),
                  "extended GameUI table must exercise a larger v1 size");
    auto* core_memory = static_cast<std::uint8_t*>(
        VirtualAlloc(nullptr, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    check(core_memory != nullptr, "fake GameUI core memory allocated");
    if (core_memory != nullptr) {
        auto* extended = reinterpret_cast<ExtendedGameUiApi*>(core_memory + 0x1000);
        std::memset(extended, 0, sizeof(*extended));
        extended->api.size = static_cast<std::uint32_t>(sizeof(ExtendedGameUiApi));
        extended->api.version = VISE_GAMEUI_API_VERSION;
        extended->api.available = 1;
        extended->api.ctx = core_memory + 0x200;
        extended->api.status =
            reinterpret_cast<decltype(extended->api.status)>(core_memory + 0x8000);
        extended->api.notice_show =
            reinterpret_cast<decltype(extended->api.notice_show)>(core_memory + 0x8010);
        extended->api.notice_cancel =
            reinterpret_cast<decltype(extended->api.notice_cancel)>(core_memory + 0x8020);
        extended->api.hud_show =
            reinterpret_cast<decltype(extended->api.hud_show)>(core_memory + 0x8030);
        extended->api.hud_poll =
            reinterpret_cast<decltype(extended->api.hud_poll)>(core_memory + 0x8040);

        CoreImage core{};
        core.base = core_memory;
        core.end = reinterpret_cast<std::uint64_t>(core_memory) + 0x10000;
        core.sections[0] = {reinterpret_cast<std::uint64_t>(core_memory) + 0x1000,
                            reinterpret_cast<std::uint64_t>(core_memory) + 0x8000,
                            IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE};
        core.sections[1] = {reinterpret_cast<std::uint64_t>(core_memory) + 0x8000,
                            reinterpret_cast<std::uint64_t>(core_memory) + 0x9000,
                            IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_EXECUTE};
        core.section_count = 2;

        const auto table_address = reinterpret_cast<std::uintptr_t>(extended);
        check(validate_candidate(core, table_address),
              "GameUI validation accepts a larger v1 table");
        check(scan_core_image(core, true) == reinterpret_cast<const vise_gameui_api_v1*>(extended),
              "GameUI scan accepts a larger v1 table");

        extended->api.size = static_cast<std::uint32_t>(sizeof(vise_gameui_api_v1));
        check(validate_candidate(core, table_address),
              "GameUI validation still accepts the exact v1 size");
        extended->api.size = static_cast<std::uint32_t>(sizeof(vise_gameui_api_v1) - 1);
        check(!validate_candidate(core, table_address),
              "GameUI validation rejects a shorter v1 table");
        VirtualFree(core_memory, 0, MEM_RELEASE);
    }

    std::printf("%s (%d failure(s))\n",
                g_failures == 0 ? "ALL PASS" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}

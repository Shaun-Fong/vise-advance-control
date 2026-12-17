// 地图（MapInputHandler）钩子：地图打开时 VISE 的脚本 tick 会停掉，on_tick() 里的
// 菜单快检没有机会运行，状态就会一直停在 on_foot。这里直接监听游戏地图输入处理器
// 的 update / bind 入口，只认处理器对象类型和最近更新时刻；发现地图输入处理器
// 在跑就立刻把按键映射切到 [menu]（不能等 MapCam 控件可见，否则游戏已经按旧状态
// 查过一批图标）。unbind / 析构入口负责清掉残留的处理器指针。
//
// 与 core/larp 的关系：入口可能已经被 InlineHook 改写成 E9（core 的钩子都用这个），
// 仍用 MinHook 套一层；MinHook 会重定位入口的 E9，两边自然串联。所有判定只读游戏
// 内存，不调用原生（natives 只能在脚本 tick 线程调用，这里可能在任意游戏线程）。
#include "ac_common.hpp"

#include <cstdint>

namespace {

constexpr std::uintptr_t kMapUpdateRva = 0x02322EA0ull;
constexpr std::uintptr_t kMapBindRva = 0x02323DF0ull;
constexpr std::uintptr_t kMapUnbindRva = 0x02322A20ull;
constexpr std::uintptr_t kMapDtorRva = 0x02322DC0ull;

// 1.0.2.1 的入口字节；update/bind/dtor 只比对 prologue，unbind 额外校验 10 字节，
// 与 Larp-Src 的 mapmouse.rs 一致。入口首字节是 E9 时视为已被其它钩子改写，仍可套。
constexpr std::uint8_t kMapUpdatePrologue[8] = {
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54};
constexpr std::uint8_t kMapBindPrologue[7] = {
    0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x40};
constexpr std::uint8_t kMapUnbindPrologue[5] = {0x56, 0x48, 0x83, 0xEC, 0x20};
constexpr std::uint8_t kMapUnbindCheck[10] = {
    0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0x79, 0x48, 0x00};
constexpr std::uint8_t kMapDtorPrologue[6] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28};

using MapUpdateFn = void* (VISE_CALL*)(void*);
using MapBindFn = void* (VISE_CALL*)(void*);
using MapUnbindFn = void* (VISE_CALL*)(void*);
using MapDtorFn = void* (VISE_CALL*)(void*, unsigned int);

MapUpdateFn g_map_update_original = nullptr;
MapBindFn g_map_bind_original = nullptr;
MapUnbindFn g_map_unbind_original = nullptr;
MapDtorFn g_map_dtor_original = nullptr;

std::atomic<bool> g_map_hooks_installed{false};
std::atomic<int> g_map_mh_status{0};
std::atomic<std::uintptr_t> g_map_base{0};
std::atomic<std::uintptr_t> g_map_handler{0};
std::atomic<unsigned long long> g_map_last_update_ms{0};
std::atomic<std::uint64_t> g_map_update_calls{0};
std::atomic<std::uint64_t> g_map_bind_calls{0};
std::atomic<std::uint64_t> g_map_unbind_calls{0};
std::atomic<std::uint64_t> g_map_dtor_calls{0};
std::atomic<std::uint64_t> g_map_switches{0};
std::atomic<unsigned long long> g_map_icon_hint_until_ms{0};
std::atomic<std::uint64_t> g_map_icon_hint_arms{0};
std::atomic<bool> g_map_failure_logged{false};

// 合成 View 按下后到游戏请求 input_icons.gfx 之间的窗口通常只有几十毫秒；给足
// 余量，同时避免 View 被拒绝（例如任务禁止打开地图）时影响图标太久。
constexpr unsigned long long kMapIconHintMs = 2000ull;

bool map_entry_looks_hookable(const std::uint8_t* entry,
                              const std::uint8_t* expected,
                              std::size_t size) {
    if (entry == nullptr || expected == nullptr || size == 0 || size > 10) {
        return false;
    }
    std::uint8_t head[10]{};
    if (!read_guarded(entry, head, size)) {
        return false;
    }
    if (head[0] == 0xE9) {
        return true;  // 已被 core/vodka 的 InlineHook 改写，MinHook 会重定位这个 E9。
    }
    return std::memcmp(head, expected, size) == 0;
}

void log_failure_once(const char* step, int status) {
    if (!g_map_failure_logged.exchange(true, std::memory_order_relaxed)) {
        log("地图: MapInputHandler 钩子安装失败（%s，MinHook=%d），暂时退回 tick 内检测",
            step, status);
    }
}

void clear_handler() {
    g_map_handler.store(0, std::memory_order_release);
    g_map_last_update_ms.store(0, std::memory_order_release);
}

void clear_icon_hint() {
    g_map_icon_hint_until_ms.store(0, std::memory_order_release);
}

// rcx 是 MapInputHandler::this。只要对象类型（vtable）匹配就记录；active/binding
// 和控件可见性可能晚几帧才成立，不能用来决定是否切 [menu]。update 每帧刷新时间戳，
// 地图关闭后时间戳自然过期，unbind/析构也会立即清掉。
void note_update(void* self) {
    const auto base = g_map_base.load(std::memory_order_acquire);
    const auto handler = reinterpret_cast<std::uintptr_t>(self);
    if (base == 0) {
        return;
    }
    if (map_input_handler_instance(base, handler)) {
        g_map_handler.store(handler, std::memory_order_release);
        g_map_last_update_ms.store(GetTickCount64(), std::memory_order_release);
        // 真正的地图输入处理器已经到了；apply_map_state() 会立即切 [menu]，
        // 后续图标请求直接看 keymap 状态，不再需要 View 阶段的提前提示。
        clear_icon_hint();
        return;
    }
    if (g_map_handler.load(std::memory_order_acquire) == handler) {
        clear_handler();
    }
}

void note_unbind_or_dtor(void* self) {
    const auto handler = reinterpret_cast<std::uintptr_t>(self);
    if (handler != 0 && g_map_handler.load(std::memory_order_acquire) == handler) {
        clear_handler();
    }
}

// 地图打开时不管 tick 有没有跑都直接切 [menu]；手机优先，VISE 自己的菜单打开时
// 不抢它的状态。set_state 是原子写，这里不碰任何需要脚本 tick 的原生。
void apply_map_state() {
    if (g_rt.menu_visible.load(std::memory_order_relaxed)) {
        return;
    }
    if (ac_keymap::state() == ac_keymap::State::Phone) {
        return;
    }
    if (!game_menu_map_open()) {
        return;
    }
    if (ac_keymap::state() != ac_keymap::State::Menu) {
        ac_keymap::set_state(ac_keymap::State::Menu);
        g_map_switches.fetch_add(1, std::memory_order_relaxed);
    }
}

void* VISE_CALL detour_map_update(void* self) {
    g_map_update_calls.fetch_add(1, std::memory_order_relaxed);
    note_update(self);
    apply_map_state();
    MapUpdateFn original = g_map_update_original;
    if (original != nullptr) {
        return original(self);
    }
    return nullptr;
}

void* VISE_CALL detour_map_bind(void* self) {
    g_map_bind_calls.fetch_add(1, std::memory_order_relaxed);
    note_update(self);
    apply_map_state();
    MapBindFn original = g_map_bind_original;
    if (original != nullptr) {
        return original(self);
    }
    return nullptr;
}

void* VISE_CALL detour_map_unbind(void* self) {
    g_map_unbind_calls.fetch_add(1, std::memory_order_relaxed);
    note_unbind_or_dtor(self);
    MapUnbindFn original = g_map_unbind_original;
    if (original != nullptr) {
        return original(self);
    }
    return nullptr;
}

void* VISE_CALL detour_map_dtor(void* self, unsigned int flags) {
    g_map_dtor_calls.fetch_add(1, std::memory_order_relaxed);
    note_unbind_or_dtor(self);
    MapDtorFn original = g_map_dtor_original;
    if (original != nullptr) {
        return original(self, flags);
    }
    return self;
}

}  // namespace

bool game_menu_map_open() {
    const auto base = g_map_base.load(std::memory_order_acquire);
    const auto handler = g_map_handler.load(std::memory_order_acquire);
    const auto last_update_ms = g_map_last_update_ms.load(std::memory_order_acquire);
    if (base == 0 || handler == 0 || last_update_ms == 0) {
        return false;
    }
    const auto now_ms = static_cast<unsigned long long>(GetTickCount64());
    // 只看 update/bind 是否仍在跑；MapCam 控件可见性在图标查询开始后才成立，
    // 不能等到它再切状态。
    return map_input_handler_active(base, handler, last_update_ms, now_ms);
}

void map_note_view_press() {
    if (g_rt.menu_visible.load(std::memory_order_relaxed)) {
        return;
    }
    const auto state = ac_keymap::state();
    if (state == ac_keymap::State::Menu || state == ac_keymap::State::Phone ||
        state == ac_keymap::State::Radio) {
        return;
    }
    const auto until_ms =
        static_cast<unsigned long long>(GetTickCount64()) + kMapIconHintMs;
    g_map_icon_hint_until_ms.store(until_ms, std::memory_order_release);
    g_map_icon_hint_arms.fetch_add(1, std::memory_order_relaxed);
}

bool game_menu_map_icon_hint() {
    const auto until_ms = g_map_icon_hint_until_ms.load(std::memory_order_acquire);
    if (until_ms == 0) {
        return false;
    }
    if (static_cast<unsigned long long>(GetTickCount64()) >= until_ms) {
        return false;
    }
    const auto state = ac_keymap::state();
    return state != ac_keymap::State::Menu && state != ac_keymap::State::Phone &&
           state != ac_keymap::State::Radio;
}

bool map_hooks_active() {
    return g_map_hooks_installed.load(std::memory_order_acquire);
}

bool install_map_hooks() {
    if (g_map_hooks_installed.load(std::memory_order_acquire)) {
        return true;
    }
    std::uint8_t* base = resolve_game_base_for_icons();
    if (base == nullptr) {
        return false;  // 游戏还没映射，on_tick() 会继续重试。
    }
    auto* update_entry = base + kMapUpdateRva;
    auto* bind_entry = base + kMapBindRva;
    auto* unbind_entry = base + kMapUnbindRva;
    auto* dtor_entry = base + kMapDtorRva;
    const bool unbind_ok =
        map_entry_looks_hookable(unbind_entry, kMapUnbindCheck, sizeof(kMapUnbindCheck));
    if (!map_entry_looks_hookable(update_entry, kMapUpdatePrologue,
                                  sizeof(kMapUpdatePrologue)) ||
        !map_entry_looks_hookable(bind_entry, kMapBindPrologue, sizeof(kMapBindPrologue)) ||
        !map_entry_looks_hookable(dtor_entry, kMapDtorPrologue, sizeof(kMapDtorPrologue))) {
        log_failure_once("入口字节不匹配", 0);
        return false;
    }
    if (!ensure_minhook()) {
        log_failure_once("MinHook 初始化失败", 0);
        return false;
    }

    g_map_update_original = nullptr;
    g_map_bind_original = nullptr;
    g_map_unbind_original = nullptr;
    g_map_dtor_original = nullptr;
    clear_handler();
    g_map_base.store(reinterpret_cast<std::uintptr_t>(base), std::memory_order_release);

    void* targets[4]{};
    void* detours[4]{};
    void** originals[4]{};
    const char* names[4]{};
    int count = 0;
    auto add_hook = [&](std::uintptr_t entry, void* detour, void** original,
                        const char* name) {
        targets[count] = reinterpret_cast<void*>(entry);
        detours[count] = detour;
        originals[count] = original;
        names[count] = name;
        ++count;
    };
    add_hook(reinterpret_cast<std::uintptr_t>(update_entry),
             reinterpret_cast<void*>(&detour_map_update),
             reinterpret_cast<void**>(&g_map_update_original), "update");
    add_hook(reinterpret_cast<std::uintptr_t>(bind_entry),
             reinterpret_cast<void*>(&detour_map_bind),
             reinterpret_cast<void**>(&g_map_bind_original), "bind");
    if (unbind_ok) {
        add_hook(reinterpret_cast<std::uintptr_t>(unbind_entry),
                 reinterpret_cast<void*>(&detour_map_unbind),
                 reinterpret_cast<void**>(&g_map_unbind_original), "unbind");
    }
    add_hook(reinterpret_cast<std::uintptr_t>(dtor_entry),
             reinterpret_cast<void*>(&detour_map_dtor),
             reinterpret_cast<void**>(&g_map_dtor_original), "dtor");

    int created = 0;
    for (; created < count; ++created) {
        MH_STATUS status = MH_CreateHook(targets[created], detours[created], originals[created]);
        if (status != MH_OK) {
            g_map_mh_status.store(static_cast<int>(status), std::memory_order_relaxed);
            for (int j = 0; j < created; ++j) {
                MH_RemoveHook(targets[j]);
                *originals[j] = nullptr;
            }
            g_map_base.store(0, std::memory_order_release);
            clear_handler();
            log_failure_once(names[created], static_cast<int>(status));
            return false;
        }
    }
    for (int i = 0; i < count; ++i) {
        MH_STATUS status = MH_EnableHook(targets[i]);
        if (status != MH_OK) {
            g_map_mh_status.store(static_cast<int>(status), std::memory_order_relaxed);
            for (int j = 0; j < count; ++j) {
                MH_DisableHook(targets[j]);
            }
            for (int j = 0; j < count; ++j) {
                MH_RemoveHook(targets[j]);
                *originals[j] = nullptr;
            }
            g_map_base.store(0, std::memory_order_release);
            clear_handler();
            log_failure_once(names[i], static_cast<int>(status));
            return false;
        }
    }

    g_map_mh_status.store(static_cast<int>(MH_OK), std::memory_order_relaxed);
    g_map_hooks_installed.store(true, std::memory_order_release);
    log("地图: 已挂钩 MapInputHandler（update=+0x%llX bind=+0x%llX unbind=%d dtor=+0x%llX）",
        static_cast<unsigned long long>(kMapUpdateRva),
        static_cast<unsigned long long>(kMapBindRva), unbind_ok ? 1 : 0,
        static_cast<unsigned long long>(kMapDtorRva));
    return true;
}

void uninstall_map_hooks() {
    clear_icon_hint();
    if (!g_map_hooks_installed.exchange(false, std::memory_order_acq_rel)) {
        return;
    }
    const auto base = g_map_base.load(std::memory_order_acquire);
    if (base != 0) {
        const std::uintptr_t entries[4] = {
            base + kMapUpdateRva, base + kMapBindRva,
            base + kMapUnbindRva, base + kMapDtorRva};
        for (std::uintptr_t entry : entries) {
            void* target = reinterpret_cast<void*>(entry);
            MH_DisableHook(target);
            MH_RemoveHook(target);
        }
    }
    g_map_update_original = nullptr;
    g_map_bind_original = nullptr;
    g_map_unbind_original = nullptr;
    g_map_dtor_original = nullptr;
    g_map_base.store(0, std::memory_order_release);
    clear_handler();
}

std::string map_diag_text() {
    char line[256]{};
    const auto base = g_map_base.load(std::memory_order_relaxed);
    const auto handler = g_map_handler.load(std::memory_order_relaxed);
    const auto last_update_ms = g_map_last_update_ms.load(std::memory_order_relaxed);
    unsigned long long age_ms = 0;
    if (last_update_ms != 0) {
        const auto now_ms = static_cast<unsigned long long>(GetTickCount64());
        age_ms = now_ms >= last_update_ms ? now_ms - last_update_ms : 0;
    }
    std::snprintf(
        line, sizeof(line),
        "  map: hooks=%d mh=%d base=0x%llX handler=0x%llX age=%llums open=%d "
        "calls=%llu/%llu/%llu/%llu sw=%llu hint=%d arms=%llu\n",
        g_map_hooks_installed.load(std::memory_order_relaxed) ? 1 : 0,
        g_map_mh_status.load(std::memory_order_relaxed),
        static_cast<unsigned long long>(base),
        static_cast<unsigned long long>(handler),
        age_ms, game_menu_map_open() ? 1 : 0,
        static_cast<unsigned long long>(g_map_update_calls.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(g_map_bind_calls.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(g_map_unbind_calls.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(g_map_dtor_calls.load(std::memory_order_relaxed)),
        static_cast<unsigned long long>(g_map_switches.load(std::memory_order_relaxed)),
        game_menu_map_icon_hint() ? 1 : 0,
        static_cast<unsigned long long>(
            g_map_icon_hint_arms.load(std::memory_order_relaxed)));
    return line;
}

// Offline unit tests for ac_game_menu.cpp/ac_map.cpp: fake HUD Screen Table,
// Out-of-Play flags, MapInputHandler map detection, the View-press early map icon
// hint, base discovery, and MinHook chaining over existing E9 hooks.

#include <Windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "ac_common.hpp"

std::atomic<std::uintptr_t> g_game_base{0};

namespace {

std::uint8_t* g_resolve_base = nullptr;

}  // namespace

std::uint8_t* resolve_game_base_for_icons() {
    return g_resolve_base;
}

bool read_guarded(const void* source, void* destination, std::size_t size) noexcept {
    if (source == nullptr || destination == nullptr) {
        return false;
    }
    __try {
        std::memcpy(destination, source, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

Runtime g_rt;

bool ensure_minhook() {
    static const bool ready = [] {
        const MH_STATUS status = MH_Initialize();
        return status == MH_OK || status == MH_ERROR_ALREADY_INITIALIZED;
    }();
    return ready;
}

void log(const char*, ...) {}

namespace ac_keymap {

namespace {

std::atomic<State> g_test_state{State::OnFoot};

}  // namespace

void set_state(State state) {
    g_test_state.store(state, std::memory_order_relaxed);
}

State state() {
    return g_test_state.load(std::memory_order_relaxed);
}

}  // namespace ac_keymap

namespace {

constexpr std::uintptr_t kManagerSlotRva = 0x0999ABD8ull;
constexpr std::uintptr_t kVisibilityThunkRva = 0x04DF8430ull;
constexpr std::uint32_t kHashPauseMenu = 0x01C46AD2u;
constexpr std::uint32_t kHashShopMenu = 0x4CE02008u;
constexpr std::size_t kImageSize = 0x0AC00000;
constexpr std::uintptr_t kOopFrontEndRva = 0x09848C01ull;
constexpr std::uintptr_t kOopUserPauseRva = 0x0ABBE2E0ull;
constexpr std::uintptr_t kOopMenuPauseRva = 0x0ABBE2E1ull;
constexpr std::uintptr_t kOopSystemPauseRva = 0x07446278ull;
constexpr std::uintptr_t kOopExtraPauseRva = 0x07453ED0ull;
constexpr std::uintptr_t kOopModalPtrRva = 0x09E24DF8ull;
constexpr std::uintptr_t kOopModalStateOff = 0x14ull;
constexpr std::uintptr_t kMapInputHandlerVtableRva = 0x061BAE50ull;
constexpr std::uintptr_t kMapHandlerCamHolderOff = 0x30ull;
constexpr std::uintptr_t kMapHandlerActiveOff = 0x3Cull;
constexpr std::uintptr_t kMapHandlerBindingOff = 0x48ull;
constexpr std::uintptr_t kMapHolderWidgetOff = 0x10ull;
constexpr std::uintptr_t kMapWidgetFlagsOff = 0x148ull;
constexpr std::uintptr_t kMapWidgetShownAOff = 0x153ull;
constexpr std::uintptr_t kMapWidgetShownBOff = 0x155ull;
constexpr std::uintptr_t kMapWidgetViewportOff = 0x1C0ull;

constexpr std::uintptr_t kMapUpdateEntryRva = 0x02322EA0ull;
constexpr std::uintptr_t kMapBindEntryRva = 0x02323DF0ull;
constexpr std::uintptr_t kMapUnbindEntryRva = 0x02322A20ull;
constexpr std::uintptr_t kMapDtorEntryRva = 0x02322DC0ull;
constexpr std::uintptr_t kMapChainStubRva = 0x02323EA0ull;
constexpr std::uint8_t kMapChainStubCode[] = {0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3};

// 最小假函数：保留 1.0.2.1 的真实入口前缀（供 MinHook 重定位），后接配对
// 的出栈指令和 ret。不会真的访问游戏对象，只用于让真实的 update/bind/unbind/dtor
// detour 链路跑起来。
constexpr std::uint8_t kMapUpdateCode[] = {
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,  // push r15/r14/r13/r12
    0x41, 0x5C, 0x41, 0x5D, 0x41, 0x5E, 0x41, 0x5F, 0xC3};
constexpr std::uint8_t kMapBindCode[] = {
    0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x40,  // push rsi/rdi/rbx; sub rsp,0x40
    0x48, 0x83, 0xC4, 0x40, 0x5B, 0x5F, 0x5E, 0xC3};
constexpr std::uint8_t kMapUnbindCode[] = {
    0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0x79, 0x48, 0x00,
    0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3};
constexpr std::uint8_t kMapDtorCode[] = {
    0x56, 0x57, 0x48, 0x83, 0xEC, 0x28,
    0x48, 0x83, 0xC4, 0x28, 0x5F, 0x5E, 0xC3};

constexpr std::size_t kManagerOff = 0x100;
constexpr std::size_t kTableOff = 0x200;
constexpr std::size_t kShopOff = 0x400;
constexpr std::size_t kPauseOff = 0x500;
constexpr std::size_t kShopVtableOff = 0x600;
constexpr std::size_t kPauseVtableOff = 0x700;
constexpr std::size_t kModalObjectOff = 0x900;
constexpr std::size_t kMapHandlerOff = 0xA00;
constexpr std::size_t kMapCamHolderOff = 0xB40;
constexpr std::size_t kMapWidgetOff = 0xC00;

int g_failures = 0;

void check(bool condition, const char* what) {
    if (condition) {
        std::printf("PASS: %s\n", what);
    } else {
        ++g_failures;
        std::printf("FAIL: %s\n", what);
    }
}

template <typename T>
void put(std::uint8_t* address, T value) {
    std::memcpy(address, &value, sizeof(value));
}

struct FakeCore {
    std::uint8_t* memory = nullptr;
    std::uintptr_t image_base = 0;
};

std::uint8_t* manager_ptr(const FakeCore& fake) { return fake.memory + kManagerOff; }
std::uint8_t* table_ptr(const FakeCore& fake) { return fake.memory + kTableOff; }
std::uint8_t* shop_ptr(const FakeCore& fake) { return fake.memory + kShopOff; }
std::uint8_t* pause_ptr(const FakeCore& fake) { return fake.memory + kPauseOff; }

void setup_component(const FakeCore& fake, std::uint8_t* component, std::uint8_t* vtable) {
    std::memset(component, 0, 0x40);
    std::memset(vtable, 0, 0x30);
    put<std::uint64_t>(component, reinterpret_cast<std::uint64_t>(vtable));
    put<std::uint64_t>(vtable + 0x28, static_cast<std::uint64_t>(fake.image_base + kVisibilityThunkRva));
    put<std::uint8_t>(component + 0x3A, 2);
    put<std::uint16_t>(component + 0x38, 0);
    put<std::uint32_t>(component + 0x34, 0);
}

void set_visible(std::uint8_t* component, bool visible) {
    put<std::uint32_t>(component + 0x34, visible ? 0u : 1u);
}

bool setup_fake(FakeCore& fake) {
    fake.memory = static_cast<std::uint8_t*>(
        VirtualAlloc(nullptr, kImageSize, MEM_RESERVE, PAGE_NOACCESS));
    if (fake.memory == nullptr) {
        return false;
    }
    const std::uintptr_t pages[] = {
        0,
        kManagerSlotRva,
        kOopFrontEndRva,
        kOopUserPauseRva,
        kOopSystemPauseRva,
        kOopExtraPauseRva,
        kOopModalPtrRva,
    };
    for (const auto rva : pages) {
        const auto page_start = rva & ~static_cast<std::uintptr_t>(0xFFF);
        auto* page = static_cast<std::uint8_t*>(
            VirtualAlloc(fake.memory + page_start, 0x1000, MEM_COMMIT, PAGE_READWRITE));
        if (page == nullptr || page != fake.memory + page_start) {
            return false;
        }
        std::memset(page, 0, 0x1000);
    }
    fake.image_base = reinterpret_cast<std::uintptr_t>(fake.memory);

    auto* manager = manager_ptr(fake);
    auto* table = table_ptr(fake);
    put<std::uint64_t>(fake.memory + kManagerSlotRva,
                       reinterpret_cast<std::uint64_t>(manager));
    put<std::uint64_t>(manager + 0x20, reinterpret_cast<std::uint64_t>(table));
    put<std::uint16_t>(manager + 0x28, 2);

    // 游戏表按 hash 升序：PauseMenu (0x01C46AD2) 在前，ShopMenu (0x4CE02008) 在后。
    put<std::uint64_t>(table, kHashPauseMenu);
    put<std::uint64_t>(table + 8, reinterpret_cast<std::uint64_t>(pause_ptr(fake)));
    put<std::uint32_t>(table + 16, kHashShopMenu);
    put<std::uint64_t>(table + 24, reinterpret_cast<std::uint64_t>(shop_ptr(fake)));

    setup_component(fake, shop_ptr(fake), fake.memory + kShopVtableOff);
    setup_component(fake, pause_ptr(fake), fake.memory + kPauseVtableOff);
    put<std::uint64_t>(fake.memory + kOopModalPtrRva,
                       reinterpret_cast<std::uint64_t>(fake.memory + kModalObjectOff));

    // 地图输入处理器：handler -> MapCam holder -> MapCam 控件 -> viewport。
    std::uint8_t* handler = fake.memory + kMapHandlerOff;
    std::memset(handler, 0, 0x60);
    put<std::uint64_t>(handler,
                       static_cast<std::uint64_t>(fake.image_base + kMapInputHandlerVtableRva));
    put<std::uint8_t>(handler + kMapHandlerActiveOff, 1);
    put<std::uint64_t>(handler + kMapHandlerBindingOff,
                       static_cast<std::uint64_t>(fake.image_base + 0x800));
    put<std::uint64_t>(handler + kMapHandlerCamHolderOff,
                       reinterpret_cast<std::uint64_t>(fake.memory + kMapCamHolderOff));
    put<std::uint64_t>(fake.memory + kMapCamHolderOff + kMapHolderWidgetOff,
                       reinterpret_cast<std::uint64_t>(fake.memory + kMapWidgetOff));
    std::uint8_t* widget = fake.memory + kMapWidgetOff;
    std::memset(widget, 0, 0x1D0);
    put<std::uint64_t>(widget,
                       static_cast<std::uint64_t>(fake.image_base + 0x880));
    put<std::uint32_t>(widget + kMapWidgetFlagsOff, 0);
    put<std::uint8_t>(widget + kMapWidgetShownAOff, 1);
    put<std::uint8_t>(widget + kMapWidgetShownBOff, 1);
    put<std::uint64_t>(widget + kMapWidgetViewportOff,
                       static_cast<std::uint64_t>(fake.image_base + 0xE00));
    return true;
}

bool commit_map_code(const FakeCore& fake, std::uintptr_t rva, const std::uint8_t* code,
                     std::size_t size) {
    const auto page_start = rva & ~static_cast<std::uintptr_t>(0xFFF);
    auto* page = static_cast<std::uint8_t*>(
        VirtualAlloc(fake.memory + page_start, 0x1000, MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    if (page == nullptr || page != fake.memory + page_start) {
        return false;
    }
    std::memcpy(fake.memory + rva, code, size);
    return FlushInstructionCache(GetCurrentProcess(), fake.memory + rva, size) != 0;
}

bool setup_map_code(const FakeCore& fake) {
    return commit_map_code(fake, kMapUpdateEntryRva, kMapUpdateCode, sizeof(kMapUpdateCode)) &&
           commit_map_code(fake, kMapBindEntryRva, kMapBindCode, sizeof(kMapBindCode)) &&
           commit_map_code(fake, kMapUnbindEntryRva, kMapUnbindCode, sizeof(kMapUnbindCode)) &&
           commit_map_code(fake, kMapDtorEntryRva, kMapDtorCode, sizeof(kMapDtorCode));
}

using MapFn0 = void* (VISE_CALL*)(void*);
using MapFnDtor = void* (VISE_CALL*)(void*, unsigned int);

}  // namespace

int main(int argc, char** argv) {
    const bool fallback_mode = argc > 1 && std::strcmp(argv[1], "fallback") == 0;
    std::printf("mode: %s\n", fallback_mode ? "fallback" : "direct");
    FakeCore fake;
    if (!setup_fake(fake)) {
        std::printf("fake core setup failed\n");
        return 2;
    }

    auto* shop = shop_ptr(fake);
    auto* pause = pause_ptr(fake);
    auto* manager = manager_ptr(fake);
    auto* table = table_ptr(fake);

    if (fallback_mode) {
        g_resolve_base = reinterpret_cast<std::uint8_t*>(fake.image_base);
        g_game_base.store(0, std::memory_order_relaxed);
        set_visible(shop, true);
        set_visible(pause, true);
        check(game_menu_screen_mask() == (kGameMenuScreenShop | kGameMenuScreenPause),
              "resolve_game_base_for_icons fallback finds both visible screens");
    } else {
        g_game_base.store(0, std::memory_order_relaxed);
        g_resolve_base = nullptr;
        check(game_menu_screen_mask() == 0, "no base and no image -> 0");
        check(game_menu_out_of_play_mask() == 0, "no base and no image -> out-of-play 0");
        g_game_base.store(fake.image_base, std::memory_order_relaxed);
        set_visible(shop, true);
        set_visible(pause, true);
        check(game_menu_screen_mask() == (kGameMenuScreenShop | kGameMenuScreenPause),
              "g_game_base path finds both visible screens");
    }

    set_visible(shop, true);
    set_visible(pause, false);
    check(game_menu_screen_mask() == kGameMenuScreenShop, "only shop visible");
    set_visible(shop, false);
    set_visible(pause, true);
    check(game_menu_screen_mask() == kGameMenuScreenPause, "only pause visible");
    set_visible(shop, false);
    set_visible(pause, false);
    check(game_menu_screen_mask() == 0, "both hidden");

    set_visible(shop, true);
    put<std::uint8_t>(shop + 0x3A, 3);
    check(game_menu_screen_mask() == 0, "wrong screen state byte");
    put<std::uint8_t>(shop + 0x3A, 2);

    put<std::uint16_t>(shop + 0x38, 1);
    check(game_menu_screen_mask() == 0, "non-zero u16 field");
    put<std::uint16_t>(shop + 0x38, 0);

    put<std::uint32_t>(shop + 0x34, 2);
    check(game_menu_screen_mask() == kGameMenuScreenShop, "vis bit 2 makes screen visible");
    set_visible(shop, true);

    put<std::uint64_t>(fake.memory + kShopVtableOff + 0x28,
                       static_cast<std::uint64_t>(fake.image_base + kVisibilityThunkRva + 1));
    check(game_menu_screen_mask() == 0, "wrong vtable accessor skipped");
    put<std::uint64_t>(fake.memory + kShopVtableOff + 0x28,
                       static_cast<std::uint64_t>(fake.image_base + kVisibilityThunkRva));

    put<std::uint64_t>(fake.memory + kManagerSlotRva, 0);
    check(game_menu_screen_mask() == 0, "null manager");
    put<std::uint64_t>(fake.memory + kManagerSlotRva, 0x10);
    check(game_menu_screen_mask() == 0, "invalid manager address is guarded");
    put<std::uint64_t>(fake.memory + kManagerSlotRva,
                       reinterpret_cast<std::uint64_t>(manager));

    put<std::uint16_t>(manager + 0x28, 0);
    check(game_menu_screen_mask() == 0, "zero screen count");
    put<std::uint16_t>(manager + 0x28, 2);

    put<std::uint64_t>(manager + 0x20, 0);
    check(game_menu_screen_mask() == 0, "null entry table");
    put<std::uint64_t>(manager + 0x20, reinterpret_cast<std::uint64_t>(table));

    set_visible(shop, true);
    set_visible(pause, true);
    check(game_menu_screen_mask() == (kGameMenuScreenShop | kGameMenuScreenPause),
          "restored state sees both screens");

    check(game_menu_out_of_play_mask() == 0, "out-of-play flags clear");
    put<std::uint8_t>(fake.memory + kOopFrontEndRva, 1);
    check(game_menu_out_of_play_mask() == kGameMenuOutOfPlayFrontEnd, "front end flag");
    put<std::uint8_t>(fake.memory + kOopFrontEndRva, 0);
    put<std::uint8_t>(fake.memory + kOopUserPauseRva, 1);
    check(game_menu_out_of_play_mask() == kGameMenuOutOfPlayUserPause, "user pause flag");
    put<std::uint8_t>(fake.memory + kOopUserPauseRva, 0);
    put<std::uint8_t>(fake.memory + kOopMenuPauseRva, 1);
    check(game_menu_out_of_play_mask() == kGameMenuOutOfPlayMenuPause, "menu pause flag");
    put<std::uint8_t>(fake.memory + kOopMenuPauseRva, 0);
    put<std::uint8_t>(fake.memory + kOopSystemPauseRva, 1);
    check(game_menu_out_of_play_mask() == kGameMenuOutOfPlaySystemPause,
          "system pause flag");
    put<std::uint8_t>(fake.memory + kOopSystemPauseRva, 0);
    put<std::uint32_t>(fake.memory + kOopExtraPauseRva, 0x100u);
    check(game_menu_out_of_play_mask() == kGameMenuOutOfPlayExtraPause, "extra pause flag");
    put<std::uint32_t>(fake.memory + kOopExtraPauseRva, 0);

    auto* modal = fake.memory + kModalObjectOff;
    std::memset(modal, 0, 0x20);
    put<std::uint64_t>(fake.memory + kOopModalPtrRva,
                       reinterpret_cast<std::uint64_t>(modal));
    check(game_menu_out_of_play_mask() == 0, "modal pointer with zero state is ignored");
    put<std::uint32_t>(modal + kOopModalStateOff, 1);
    check(game_menu_out_of_play_mask() == kGameMenuOutOfPlayModal, "modal state flag");
    put<std::uint64_t>(fake.memory + kOopModalPtrRva, 0x10);
    check(game_menu_out_of_play_mask() == 0, "invalid modal pointer is guarded");
    put<std::uint32_t>(modal + kOopModalStateOff, 0);
    put<std::uint64_t>(fake.memory + kOopModalPtrRva,
                       reinterpret_cast<std::uint64_t>(modal));
    put<std::uint8_t>(fake.memory + kOopFrontEndRva, 1);
    put<std::uint8_t>(fake.memory + kOopUserPauseRva, 1);
    put<std::uint8_t>(fake.memory + kOopSystemPauseRva, 1);
    put<std::uint32_t>(fake.memory + kOopExtraPauseRva, 1);
    check(game_menu_out_of_play_mask() ==
              (kGameMenuOutOfPlayFrontEnd | kGameMenuOutOfPlayUserPause |
               kGameMenuOutOfPlaySystemPause | kGameMenuOutOfPlayExtraPause),
          "combined out-of-play mask");
    put<std::uint8_t>(fake.memory + kOopFrontEndRva, 0);
    put<std::uint8_t>(fake.memory + kOopUserPauseRva, 0);
    put<std::uint8_t>(fake.memory + kOopSystemPauseRva, 0);
    put<std::uint32_t>(fake.memory + kOopExtraPauseRva, 0);
    check(game_menu_out_of_play_mask() == 0, "out-of-play flags cleared");

    auto* map_handler = fake.memory + kMapHandlerOff;
    auto* map_widget = fake.memory + kMapWidgetOff;
    check(map_input_handler_instance(fake.image_base,
                                     reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler instance recognizes vtable");
    check(!map_input_handler_instance(fake.image_base, 0x10),
          "map handler instance rejects invalid pointer");
    check(map_input_handler_bound(fake.image_base,
                                  reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler bound");
    check(map_input_handler_visible(fake.image_base,
                                    reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler visible");
    check(map_input_handler_active(fake.image_base,
                                   reinterpret_cast<std::uintptr_t>(map_handler),
                                   1000ull, 1250ull),
          "map handler recent at 250ms boundary");
    check(!map_input_handler_active(fake.image_base,
                                    reinterpret_cast<std::uintptr_t>(map_handler),
                                    1000ull, 1251ull),
          "map handler stale after 250ms");
    check(!map_input_handler_active(fake.image_base,
                                    reinterpret_cast<std::uintptr_t>(map_handler),
                                    0ull, 1000ull),
          "map handler never updated");

    put<std::uint32_t>(map_widget + kMapWidgetFlagsOff, 0x400u);
    check(map_input_handler_active(fake.image_base,
                                   reinterpret_cast<std::uintptr_t>(map_handler),
                                   1000ull, 1250ull),
          "map active ignores widget visibility");
    put<std::uint32_t>(map_widget + kMapWidgetFlagsOff, 0);

    put<std::uint64_t>(map_handler, 0x10);
    check(!map_input_handler_bound(fake.image_base,
                                   reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler wrong vtable");
    put<std::uint64_t>(map_handler,
                       static_cast<std::uint64_t>(fake.image_base + kMapInputHandlerVtableRva));
    put<std::uint8_t>(map_handler + kMapHandlerActiveOff, 0);
    check(!map_input_handler_bound(fake.image_base,
                                   reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler inactive");
    check(map_input_handler_active(fake.image_base,
                                   reinterpret_cast<std::uintptr_t>(map_handler),
                                   1000ull, 1250ull),
          "map active ignores handler active flag");
    put<std::uint8_t>(map_handler + kMapHandlerActiveOff, 1);
    put<std::uint64_t>(map_handler + kMapHandlerBindingOff, 0x10);
    check(!map_input_handler_bound(fake.image_base,
                                   reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler invalid binding");
    put<std::uint64_t>(map_handler + kMapHandlerBindingOff,
                       static_cast<std::uint64_t>(fake.image_base + 0x800));
    check(!map_input_handler_bound(fake.image_base, 0x10), "map handler invalid pointer");

    put<std::uint64_t>(map_handler + kMapHandlerCamHolderOff, 0x10);
    check(!map_input_handler_visible(fake.image_base,
                                     reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler invalid cam holder");
    put<std::uint64_t>(map_handler + kMapHandlerCamHolderOff,
                       reinterpret_cast<std::uint64_t>(fake.memory + kMapCamHolderOff));
    put<std::uint64_t>(fake.memory + kMapCamHolderOff + kMapHolderWidgetOff, 0x10);
    check(!map_input_handler_visible(fake.image_base,
                                     reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler invalid widget");
    put<std::uint64_t>(fake.memory + kMapCamHolderOff + kMapHolderWidgetOff,
                       reinterpret_cast<std::uint64_t>(map_widget));

    put<std::uint64_t>(map_widget, 0x10);
    check(!map_input_handler_visible(fake.image_base,
                                     reinterpret_cast<std::uintptr_t>(map_handler)),
          "map widget invalid vtable");
    put<std::uint64_t>(map_widget, static_cast<std::uint64_t>(fake.image_base + 0x880));
    put<std::uint32_t>(map_widget + kMapWidgetFlagsOff, 0x400u);
    check(!map_input_handler_visible(fake.image_base,
                                     reinterpret_cast<std::uintptr_t>(map_handler)),
          "map widget hidden flag");
    put<std::uint32_t>(map_widget + kMapWidgetFlagsOff, 0);
    put<std::uint8_t>(map_widget + kMapWidgetShownAOff, 0);
    check(!map_input_handler_visible(fake.image_base,
                                     reinterpret_cast<std::uintptr_t>(map_handler)),
          "map widget shown A byte");
    put<std::uint8_t>(map_widget + kMapWidgetShownAOff, 1);
    put<std::uint8_t>(map_widget + kMapWidgetShownBOff, 0);
    check(!map_input_handler_visible(fake.image_base,
                                     reinterpret_cast<std::uintptr_t>(map_handler)),
          "map widget shown B byte");
    put<std::uint8_t>(map_widget + kMapWidgetShownBOff, 1);
    put<std::uint64_t>(map_widget + kMapWidgetViewportOff, 0);
    check(!map_input_handler_visible(fake.image_base,
                                     reinterpret_cast<std::uintptr_t>(map_handler)),
          "map widget missing viewport");
    put<std::uint64_t>(map_widget + kMapWidgetViewportOff,
                       static_cast<std::uint64_t>(fake.image_base + 0xE00));
    check(map_input_handler_visible(fake.image_base,
                                    reinterpret_cast<std::uintptr_t>(map_handler)),
          "map handler restored");

    ac_keymap::set_state(ac_keymap::State::OnFoot);
    g_rt.menu_visible.store(false, std::memory_order_relaxed);
    check(!game_menu_map_icon_hint(), "map icon hint starts inactive");
    g_rt.menu_visible.store(true, std::memory_order_relaxed);
    map_note_view_press();
    check(!game_menu_map_icon_hint(), "VISE menu view press does not arm map icon hint");
    g_rt.menu_visible.store(false, std::memory_order_relaxed);
    for (auto state : {ac_keymap::State::Menu, ac_keymap::State::Phone,
                       ac_keymap::State::Radio}) {
        ac_keymap::set_state(state);
        map_note_view_press();
        check(!game_menu_map_icon_hint(),
              "non-gameplay state view press does not arm map icon hint");
    }
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    map_note_view_press();
    check(game_menu_map_icon_hint(), "gameplay view press arms map icon hint");
    ac_keymap::set_state(ac_keymap::State::Menu);
    check(!game_menu_map_icon_hint(),
          "menu state bypasses the early map icon hint");
    ac_keymap::set_state(ac_keymap::State::OnFoot);
    check(game_menu_map_icon_hint(),
          "map icon hint resumes while gameplay state is still current");

    const bool map_code_ok = setup_map_code(fake);
    check(map_code_ok, "map hook code pages setup");
    if (map_code_ok) {
        g_resolve_base = reinterpret_cast<std::uint8_t*>(fake.image_base);
        g_rt.menu_visible.store(false, std::memory_order_relaxed);
        ac_keymap::set_state(ac_keymap::State::OnFoot);
        check(!map_hooks_active(), "map hooks inactive before install");
        const bool installed = install_map_hooks();
        check(installed, "map hook installation succeeds");
        check(map_hooks_active(), "map hooks active after install");
        if (installed) {
            auto* handler = reinterpret_cast<void*>(fake.memory + kMapHandlerOff);
            const auto update_fn =
                reinterpret_cast<MapFn0>(fake.image_base + kMapUpdateEntryRva);
            const auto bind_fn = reinterpret_cast<MapFn0>(fake.image_base + kMapBindEntryRva);
            const auto unbind_fn =
                reinterpret_cast<MapFn0>(fake.image_base + kMapUnbindEntryRva);
            const auto dtor_fn =
                reinterpret_cast<MapFnDtor>(fake.image_base + kMapDtorEntryRva);

            check(!game_menu_map_open(), "map not open before first handler call");
            ac_keymap::set_state(ac_keymap::State::OnFoot);
            update_fn(handler);
            check(game_menu_map_open(), "update hook detects open map");
            check(ac_keymap::state() == ac_keymap::State::Menu,
                  "update hook switches keymap to menu without tick");
            check(!game_menu_map_icon_hint(),
                  "real map update clears the early icon hint");
            const std::string diag = map_diag_text();
            check(diag.find("hooks=1") != std::string::npos,
                  "map diag reports hooks installed");
            check(diag.find("calls=1/0/0/0") != std::string::npos,
                  "map diag counts update call");
            check(diag.find("sw=1") != std::string::npos,
                  "map diag counts state switch");
            check(diag.find("hint=0 arms=1") != std::string::npos,
                  "map diag reports early icon hint activity");

            // 地图开始查询图标时 MapCam 控件往往还没标记可见。状态必须已经切到
            // [menu]，不能再等可见性，否则游戏会按 on_foot 取错前几个图标。
            put<std::uint32_t>(map_widget + kMapWidgetFlagsOff, 0x400u);
            ac_keymap::set_state(ac_keymap::State::OnFoot);
            update_fn(handler);
            check(game_menu_map_open(), "hidden map widget still counts as open");
            check(ac_keymap::state() == ac_keymap::State::Menu,
                  "update hook switches to menu while widget is still hidden");
            put<std::uint32_t>(map_widget + kMapWidgetFlagsOff, 0);

            g_rt.menu_visible.store(true, std::memory_order_relaxed);
            ac_keymap::set_state(ac_keymap::State::OnFoot);
            update_fn(handler);
            check(game_menu_map_open(), "map still open while VISE menu is visible");
            check(ac_keymap::state() == ac_keymap::State::OnFoot,
                  "VISE menu visibility keeps map hook from overriding state");
            g_rt.menu_visible.store(false, std::memory_order_relaxed);
            update_fn(handler);
            check(ac_keymap::state() == ac_keymap::State::Menu,
                  "state returns to menu once VISE menu hides");

            ac_keymap::set_state(ac_keymap::State::Phone);
            update_fn(handler);
            check(ac_keymap::state() == ac_keymap::State::Phone,
                  "phone state keeps priority over map");
            ac_keymap::set_state(ac_keymap::State::OnFoot);

            unbind_fn(handler);
            check(!game_menu_map_open(), "unbind hook clears live map handler");
            ac_keymap::set_state(ac_keymap::State::OnFoot);
            bind_fn(handler);
            check(game_menu_map_open(), "bind hook detects open map");
            check(ac_keymap::state() == ac_keymap::State::Menu,
                  "bind hook switches keymap to menu");
            unbind_fn(handler);
            bind_fn(handler);
            dtor_fn(handler, 0);
            check(!game_menu_map_open(), "destructor hook clears live map handler");
            ac_keymap::set_state(ac_keymap::State::OnFoot);
            map_note_view_press();
            check(game_menu_map_icon_hint(), "view press re-arms map icon hint");
        }
        uninstall_map_hooks();
        check(!map_hooks_active(), "map hooks inactive after uninstall");
        check(!game_menu_map_icon_hint(), "uninstall clears the early map icon hint");

        // On Vodka, Larp's mapmouse writes E9 jumps at these same entries before
        // VISE plugins load. Verify MinHook chains on an existing E9 without
        // losing map detection, state switching, or the original call.
        std::uint8_t e9_update[8] = {0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90};
        const auto rel = static_cast<std::int32_t>(
            kMapChainStubRva - (kMapUpdateEntryRva + 5));
        std::memcpy(e9_update + 1, &rel, sizeof(rel));
        check(commit_map_code(fake, kMapChainStubRva, kMapChainStubCode,
                              sizeof(kMapChainStubCode)),
              "E9 chain stub page setup");
        check(commit_map_code(fake, kMapUpdateEntryRva, e9_update, sizeof(e9_update)),
              "existing E9 update entry setup");
        ac_keymap::set_state(ac_keymap::State::OnFoot);
        const bool e9_installed = install_map_hooks();
        check(e9_installed, "map hook installation over existing E9 succeeds");
        if (e9_installed) {
            auto* handler = reinterpret_cast<void*>(fake.memory + kMapHandlerOff);
            const auto update_fn =
                reinterpret_cast<MapFn0>(fake.image_base + kMapUpdateEntryRva);
            const void* result = update_fn(handler);
            check(result == reinterpret_cast<void*>(1),
                  "map hook chains through existing E9 hook");
            check(game_menu_map_open(), "existing E9 hook still detects open map");
            check(ac_keymap::state() == ac_keymap::State::Menu,
                  "existing E9 hook still switches keymap to menu");
        }
        uninstall_map_hooks();
        check(!map_hooks_active(), "map hooks inactive after E9 test uninstall");
    }

    if (fake.memory != nullptr) {
        VirtualFree(fake.memory, 0, MEM_RELEASE);
    }
    std::printf("\n%s (%d failure(s))\n", g_failures == 0 ? "ALL PASS" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}

// Offline unit test for ac_game_menu.cpp: fake HUD Screen Table, visibility rules,
// failed reads, and both base-discovery paths.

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

constexpr std::size_t kManagerOff = 0x100;
constexpr std::size_t kTableOff = 0x200;
constexpr std::size_t kShopOff = 0x400;
constexpr std::size_t kPauseOff = 0x500;
constexpr std::size_t kShopVtableOff = 0x600;
constexpr std::size_t kPauseVtableOff = 0x700;
constexpr std::size_t kModalObjectOff = 0x900;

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
    put<std::uint32_t>(table, kHashPauseMenu);
    put<std::uint64_t>(table + 8, reinterpret_cast<std::uint64_t>(pause_ptr(fake)));
    put<std::uint32_t>(table + 16, kHashShopMenu);
    put<std::uint64_t>(table + 24, reinterpret_cast<std::uint64_t>(shop_ptr(fake)));

    setup_component(fake, shop_ptr(fake), fake.memory + kShopVtableOff);
    setup_component(fake, pause_ptr(fake), fake.memory + kPauseVtableOff);
    put<std::uint64_t>(fake.memory + kOopModalPtrRva,
                       reinterpret_cast<std::uint64_t>(fake.memory + kModalObjectOff));
    return true;
}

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

    if (fake.memory != nullptr) {
        VirtualFree(fake.memory, 0, MEM_RELEASE);
    }
    std::printf("\n%s (%d failure(s))\n", g_failures == 0 ? "ALL PASS" : "FAILED", g_failures);
    return g_failures == 0 ? 0 : 1;
}

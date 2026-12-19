// 离线测试：原生 1:1 瞄准的光标捕获状态机与启用条件（ac_cursor.hpp 纯逻辑）。
#include "ac_cursor.hpp"

#include <cstdio>

namespace {

int g_failed = 0;

#define EXPECT(cond)                                                           \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++g_failed;                                                        \
        }                                                                      \
    } while (false)

void test_capture_baseline_and_bounds() {
    ac_cursor::Capture cap;
    EXPECT(!cap.active());
    int dx = 123;
    int dy = 456;
    // 第一次 GetCursorPos 只建立基准，不产生位移。
    EXPECT(!cap.on_get(100, 200, dx, dy));
    EXPECT(cap.active());
    EXPECT(dx == 0 && dy == 0);
    EXPECT(cap.anchor_x() == 100 && cap.anchor_y() == 200);

    // 之后的读数与基准之差就是本次的鼠标位移。
    EXPECT(cap.on_get(105, 190, dx, dy));
    EXPECT(dx == 5 && dy == -10);
    EXPECT(cap.anchor_x() == 100 && cap.anchor_y() == 200);

    // 光标被程序拉回基准后，再读同一个位置不应重复累计。
    dx = dy = 999;
    EXPECT(!cap.on_get(100, 200, dx, dy));
    EXPECT(dx == 0 && dy == 0);

    // 启动器自己 SetCursorPos 的新位置才是下一帧的锚点。
    cap.on_set(300, 400);
    EXPECT(cap.active());
    EXPECT(cap.anchor_x() == 300 && cap.anchor_y() == 400);
    EXPECT(cap.on_get(298, 405, dx, dy));
    EXPECT(dx == -2 && dy == 5);

    // 回到菜单/关闭原生瞄准后 reset：下次进入玩法必须重新建立基准，
    // 不能把菜单里停留的真实光标位置算成第一帧的巨大位移。
    cap.reset();
    EXPECT(!cap.active());
    EXPECT(!cap.on_get(640, 360, dx, dy));
    EXPECT(dx == 0 && dy == 0);
    EXPECT(cap.anchor_x() == 640 && cap.anchor_y() == 360);

    // 重新接管时插件会先把真实光标钉到窗口中心并记成锚点；回到玩法后的第一次读取
    // 应直接以这个中心为准，不能把菜单光标位置算成位移。
    cap.reset();
    EXPECT(!cap.active());
    cap.on_set(640, 360);
    EXPECT(cap.active());
    dx = dy = 999;
    EXPECT(!cap.on_get(640, 360, dx, dy));
    EXPECT(dx == 0 && dy == 0);
    EXPECT(cap.on_get(645, 350, dx, dy));
    EXPECT(dx == 5 && dy == -10);
}

void test_capture_gate() {
    // 全部条件满足才接管。
    EXPECT(ac_cursor::capture_allowed(true, true, true, false, false, false, false));

    EXPECT(!ac_cursor::capture_allowed(false, true, true, false, false, false, false));
    EXPECT(!ac_cursor::capture_allowed(true, false, true, false, false, false, false));
    EXPECT(!ac_cursor::capture_allowed(true, true, false, false, false, false, false));
    EXPECT(!ac_cursor::capture_allowed(true, true, true, true, false, false, false));
    EXPECT(!ac_cursor::capture_allowed(true, true, true, false, true, false, false));
    EXPECT(!ac_cursor::capture_allowed(true, true, true, false, false, true, false));
    EXPECT(!ac_cursor::capture_allowed(true, true, true, false, false, false, true));
}

void test_cursor_delta_axes() {
    int dx = 0;
    int dy = 0;
    // GetCursorPos 与 RAWMOUSE 相对位移都是 y 向下为正；不得翻转。
    ac_cursor::cursor_delta_to_raw(5, 10, dx, dy);
    EXPECT(dx == 5 && dy == 10);
    ac_cursor::cursor_delta_to_raw(-3, -7, dx, dy);
    EXPECT(dx == -3 && dy == -7);
    ac_cursor::cursor_delta_to_raw(0, 0, dx, dy);
    EXPECT(dx == 0 && dy == 0);
}

}  // namespace

int main() {
    test_capture_baseline_and_bounds();
    test_capture_gate();
    test_cursor_delta_axes();
    if (g_failed != 0) {
        std::fprintf(stderr, "cursor_test: %d failure(s)\n", g_failed);
        return 1;
    }
    std::printf("cursor_test: ok\n");
    return 0;
}

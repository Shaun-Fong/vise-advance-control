// 原生 1:1 瞄准的鼠标来源适配（纯逻辑，不调用 Win32，便于离线测试）。
//
// 部分启动器（vodka 的 HLE 输入层）不把鼠标位移交给游戏的 Raw Input 或 GameInput，
// 而是在“鼠标转手柄”里反复 GetCursorPos() 读光标位置，再用 SetCursorPos() 把光标
// 拉回窗口中心，把相对中心的位移平滑成右摇杆。插件已经把 look_pull 挂上并自己注入
// 视角后，还要把这条光标路径也接管：Hook GetCursorPos 时返回固定锚点并把真实位移
// 喂给 feed_native_mouse()，同时把光标拉回锚点，让启动器每一帧都以为鼠标没动。
#pragma once

namespace ac_cursor {

// 一次捕获过程的状态：anchor 是启动器最近一次 SetCursorPos 的落点（通常是窗口中心），
// 也是返回给启动器的光标记账点。第一次读只记录当前位置，不产生位移。
class Capture {
public:
    void reset() noexcept { active_ = false; }

    bool active() const noexcept { return active_; }
    int anchor_x() const noexcept { return anchor_x_; }
    int anchor_y() const noexcept { return anchor_y_; }

    // real_x/real_y 是 GetCursorPos 读到的真实位置。
    // 返回 true 表示读到了有效位移，调用方应把光标拉回 anchor，并把 dx/dy 交给
    // feed_native_mouse()；返回 false 表示只是建立基准或没有移动。
    bool on_get(int real_x, int real_y, int& dx, int& dy) noexcept {
        if (!active_) {
            active_ = true;
            anchor_x_ = real_x;
            anchor_y_ = real_y;
            dx = 0;
            dy = 0;
            return false;
        }
        dx = real_x - anchor_x_;
        dy = real_y - anchor_y_;
        return dx != 0 || dy != 0;
    }

    // 程序（启动器）自己调用了 SetCursorPos(x, y)：那才是它下一帧期望的基准点。
    // 插件自己拉回 anchor 时不要调这个函数。
    void on_set(int x, int y) noexcept {
        active_ = true;
        anchor_x_ = x;
        anchor_y_ = y;
    }

private:
    bool active_ = false;
    int anchor_x_ = 0;
    int anchor_y_ = 0;
};

// GetCursorPos 的 y 向下为正；RAWMOUSE 相对位移 lLastY 同样是向下为正
// （Microsoft RAWMOUSE 文档，vodka mouselook.rs:325 “mouse up (dy < 0) raises the
// pitch”）。look_pull 原生注入按 RAWMOUSE 语义处理，所以光标屏幕位移直接喂入，不要翻 y。
inline void cursor_delta_to_raw(int screen_dx, int screen_dy, int& raw_dx,
                                int& raw_dy) noexcept {
    raw_dx = screen_dx;
    raw_dy = screen_dy;
}

// 是否允许接管光标路径。只在实际屏蔽且处于玩法阶段、look_pull 已挂上、原生瞄准
// 已开启、没有打开任何菜单/地图/手机时接管。菜单和手机界面需要真实光标。
inline bool capture_allowed(bool input_blocked, bool native_aim, bool look_hooked,
                            bool vise_menu_visible, bool game_menu_open,
                            bool menu_state, bool phone_state) noexcept {
    return input_blocked && native_aim && look_hooked && !vise_menu_visible &&
           !game_menu_open && !menu_state && !phone_state;
}

}  // namespace ac_cursor

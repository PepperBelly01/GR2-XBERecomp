// The name screen (Name Profile) with the mouse. GR2's name entry is a wheel of 26 letters picked with the left stick
// (A at the top, clockwise) and A; the stick let go shows ACCEPT in the middle, A then takes the name. The wheel keeps
// no state to find (it reads the stick each frame), so the screen is known by its own texture: the L / R icons
// beside it (128x128 de9216856f6f1e5f, from a texture dump) drawn in the last 200 ms. While it is up the cursor points the
// stick from the wheel's middle (hover a letter: it lights), a left click presses A (core/keyboard.cpp's menu click,
// allowed by menus.cpp while NameWheelUp), and the cursor in the middle lets the stick go: ACCEPT, a click takes it.
// The wheel's middle on the screen: the menus are 4:3 (pillarboxed on a wider window), the middle at half the width
// and 0.514 of the height, the letters 0.22 of the height out, ACCEPT inside 0.15 (measured on a 2000 x 1125 shot).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/input.h"
#include "core/log.h"
#include "gpu/texturedumper.h"

namespace {

// the L and R buttons' icons (128x128 de9216856f6f1e5f, with a ring arc), up the whole time the wheel is: its middle
// emblem (fb8e58ffd97307fa) shows only while a letter is lit, which needs the stick, which needs the wheel known
constexpr uint64_t kWheelEmblem = 0xde9216856f6f1e5full;
constexpr float kMiddleY = 0.514f;  // of the window's height
constexpr float kAccept = 0.15f;    // the middle's reach, of the height: the stick let go there
std::atomic<bool> g_up{false};

// The same icons are drawn elsewhere too: split screen's Server Settings shows them on each player's part, and the
// cursor then steered that menu up, down, left and right without end (user, 2026-12-04). The name screen draws the
// texture three times (log, 2026-12-04): L (-0.705..-0.599, 0.144..0.319), R (0.595..0.701, ...) and the wheel's ring
// itself (-0.292..0.289, -0.427..0.365): that big ring in the middle is the wheel.
bool WheelDrawn() {
    static bool watched = (gpu::texturedumper::WatchBoxes(kWheelEmblem), true);
    (void)watched;
    static int was = -1;
    if (!gpu::texturedumper::DrawnWithin(kWheelEmblem, 200)) {
        was = 0;  // gone: the next screen drawing it must show the ring again
        return false;
    }
    std::vector<gpu::texturedumper::DrawBox> boxes = gpu::texturedumper::DrawnBoxes(kWheelEmblem);
    if (boxes.empty()) return was == 1;  // none in the last whole frame: as before
    bool wheel = false;
    for (const auto& b : boxes) {
        float cx = (b.x0 + b.x1) * 0.5f, cy = (b.y0 + b.y1) * 0.5f;
        if (std::fabs(cx) < 0.1f && std::fabs(cy + 0.03f) < 0.15f && b.x1 - b.x0 > 0.3f && b.y1 - b.y0 > 0.4f) wheel = true;
    }
    // the ring shrinks while a letter is lit (-0.19..0.19, -0.26..0.24; it flickered ACCEPT: user, 2026-12-04), and
    // once up the wheel stays up while the texture is drawn at all
    if (was == 1) wheel = true;
    // where they were, each time the answer changes (the log: which screens draw them where)
    if (int(wheel) != was) {
        std::string at;
        char buf[64];
        for (const auto& b : boxes)
            snprintf(buf, sizeof buf, " (%.3f..%.3f, %.3f..%.3f)", b.x0, b.x1, b.y0, b.y1), at += buf;
        LOGR("gr2: name wheel icons drawn at%s: %s", at.c_str(), wheel ? "the wheel" : "another screen, not the wheel");
        was = wheel;
    }
    return wheel;
}

}  // namespace

// the name wheel is on screen (menus.cpp lets a left click press A there)
bool NameWheelUp() { return g_up.load(); }

// the pad hook (movement.cpp's MovementPad): the cursor points the left stick
void NameEntryPad(int port, input::Pad& pad) {
    if (port != input::KeyboardPort()) return;  // the keyboard's player (Input Devices), port 0 by default
    bool up = WheelDrawn();
    if (up != g_up.load()) LOGR("gr2: name wheel %s", up ? "up: the mouse points the letters" : "gone");
    g_up = up;
    if (!up || input::UsingPad()) return;
    int x, y, w, h;
    if (!input::CursorInWindow(x, y, w, h) || h <= 0) return;
    float dx = (x - w * 0.5f) / h, dy = (y - h * kMiddleY) / h;  // in heights, y down
    float dist = std::sqrt(dx * dx + dy * dy);
    if (dist < kAccept) {
        pad.lx = pad.ly = 0;  // the middle: ACCEPT
        return;
    }
    pad.lx = int16_t(dx / dist * 32000.0f);
    pad.ly = int16_t(-dy / dist * 32000.0f);  // up is +y
}

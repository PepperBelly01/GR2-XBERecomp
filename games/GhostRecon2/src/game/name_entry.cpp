// The name screen (Name Profile) with the mouse. GR2's name entry is a wheel of 26 letters picked with the left stick
// (A at the top, clockwise) and A; the stick let go shows ACCEPT in the middle, A then takes the name. The wheel keeps
// no state to find (it reads the stick each frame), so the screen is known by its own texture: the L / R icons
// beside it (128x128 c6fc01ec2e46e986, from a texture dump) drawn in the last 200 ms. While it is up the cursor points the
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

#include "core/input.h"
#include "core/log.h"
#include "gpu/texturedumper.h"

namespace {

// the L and R buttons' icons (128x128 c6fc01ec2e46e986, with a ring arc), up the whole time the wheel is: its middle
// emblem (fb8e58ffd97307fa) shows only while a letter is lit, which needs the stick, which needs the wheel known
constexpr uint64_t kWheelEmblem = 0xc6fc01ec2e46e986ull;
constexpr float kMiddleY = 0.514f;  // of the window's height
constexpr float kAccept = 0.15f;    // the middle's reach, of the height: the stick let go there
std::atomic<bool> g_up{false};

bool WheelDrawn() {
    static bool watched = (gpu::texturedumper::Watch(kWheelEmblem), true);
    (void)watched;
    return gpu::texturedumper::DrawnWithin(kWheelEmblem, 200);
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

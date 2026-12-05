// Keyboard and mouse in the game's menus. The runtime is told when a game menu has the input (input::SetGameMenu):
// the cursor is then free, the mouse does not look, and the keys work the menu with the runtime's own menu layout
// (core/keyboard.cpp MergeKeyboard): Enter / Space / a click A, Escape / Backspace / right click B, the arrows and the
// wheel the D-pad, Q / E the shoulders.
// A menu is: a frame with no 3D (the front end, loading, movies: gpu::screen2d::Frame3D), or play paused (the pause
// menu: the game clock [0x5DA048] + 0xBC stops; the frame's dt is + 0xB8).
// Escape on the pause menu is B (the game's Back): if it does not close it, Start is to be pressed instead (as
// AARoaS): not done until tested.
// A left click presses A on the item highlighted (the items under the cursor are not known: hovering does not move it).

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <cstring>


#include "core/input.h"
#include "core/log.h"
#include "gpu/screen2d.h"
#include "kernel/kernel.h"
#include "xdk/d3d8.h"

void KeyIconsFrame(bool menu, bool paused);  // key_icons.cpp
bool KeyboardLoadout(float part[5]);         // key_icons.cpp: split screen, the keyboard player's loadout open
bool NameWheelUp();  // name_entry.cpp
bool MenuMouseFrame(bool in_menu, bool front_end, const float* part);  // menu_mouse.cpp

namespace {

constexpr uint32_t kClock = 0x005FB2B8;  // pointer: + 0xBC the game time, + 0xB8 the frame's dt
constexpr int kPausedFrames = 3;          // frames the clock stood still before play counts as paused

float GameTime() {
    uint32_t clock = kernel::R32(kClock);
    if (!clock) return -1;
    uint32_t bits = kernel::R32(clock + 0xBC);
    float t;
    std::memcpy(&t, &bits, 4);
    return t;
}

}  // namespace

bool g_game_paused = false;  // the game clock stood still in a 3D frame: the pause menu

// once a frame (hooks.cpp, the frame limiter)
void MenusFrame() {
    static float last = -1;
    static int still = 0;
    float t = GameTime();
    still = t >= 0 && t == last ? still + 1 : 0;
    last = t;
    // A front end menu that draws 3D (the Profile List's soldier) counted as play and was shown stretched: the player's
    // view camera (widescreen.cpp, 0x53B45's) set up in none of the last kFrontEndFrames frames is a front end menu
    // (a paused mission still draws through it): shown 4:3 like the rest
    constexpr int kFrontEndFrames = 5;
    extern uint32_t g_view_setups;
    static uint32_t setups_was = 0;
    static int no_view = 0;
    no_view = g_view_setups != setups_was ? 0 : no_view + 1;
    setups_was = g_view_setups;
    bool front_end = no_view >= kFrontEndFrames;  // the clock stands still in the front end too: not a test
    static bool front_end_was = false;
    if (front_end != front_end_was) LOGR("gr2: menus: %s", front_end ? "front end (no play view)" : "play view back");
    front_end_was = front_end;
    gpu::screen2d::SetMenuFrame(front_end);
    bool world = gpu::screen2d::Frame3D();
    bool paused = world && still >= kPausedFrames;
    float part[5] = {};
    bool loadout = world && !paused && KeyboardLoadout(part);  // co-op does not pause for it
    bool menu = !world || paused || loadout;
    static bool was_menu = false, was_paused = false;
    if (menu != was_menu || paused != was_paused)
        LOGR("gr2: menus: %s%s", menu ? "a menu has the input" : "play", paused ? " (paused)" : "");
    was_menu = menu;
    was_paused = paused;
    g_game_paused = paused;
    input::SetGameMenu(menu);
    KeyIconsFrame(menu, paused);  // key_icons.cpp: button icons as keys while the keyboard and mouse are used
    // a left click presses A (accept) only on the highlighted item or the Accept prompt (menu_mouse.cpp), and anywhere on
    // the name wheel (its letters follow the cursor, name_entry.cpp)
    bool accept_here = MenuMouseFrame(menu, front_end, loadout ? part : nullptr);  // icons and arrows in the front end only, not the Start menu
    input::SetMenuClick(accept_here || NameWheelUp());
    // a cutscene (its world drawn in a letterbox, d3d::Letterbox) in play: a left click skips it (A; any button
    // does, the fire trigger the click is in play does not; user, 2026-11-25)
    bool letterbox = d3d::Letterbox();
    static bool letterbox_was = false;
    if (letterbox != letterbox_was) LOGR("gr2: letterbox %s (%s)", letterbox ? "on" : "off", menu ? "menu" : "play");
    letterbox_was = letterbox;
    bool cutscene = !menu && letterbox;
    static bool cutscene_was = false;
    if (cutscene != cutscene_was) LOGR("gr2: cutscene %s", cutscene ? "up: a left click skips it" : "over");
    cutscene_was = cutscene;
    static bool click_was = false;
    bool click = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    if (cutscene && click && !click_was && !input::UsingPad()) input::PressMenuAnalog(1u << 0, 90);
    click_was = click;
}

// Hold menus (A, B, X, Y held: Inventory and the rest, picked with the D-pad). The menus' input handler (0x67A30,
// this = the menu manager 0x00CF6B00, highlight at +0xA8) highlights a slot on a D-pad press (0x1A8890) and picks it
// on the release: 0x66790(slot, player), thiscall, ret 8, called at 0x67AD8. From the keyboard and mouse the pick
// waits for the menu key's release (input::RadialMenuHeld; the runtime then presses the last direction again and
// lets it go with the menu button still held), so the mouse can sweep the options; a controller picks as on console.
// Found 2026-11-20 with menu_probe.cpp (F12).
#include "xdk/hle.h"

X86_EXTERN_FUNC(__imp__sub_00066DB0);
X86_FUNC(sub_00066DB0) {
    constexpr uint32_t kFromRelease = 0x000680AD;  // the return address of the call at 0x67AD8
    if (X86_MEM32(ctx.esp) == kFromRelease && input::RadialMenuHeld()) {
        ctx.esp += 4 + 8;  // returns without picking (ret 8)
        return;
    }
    __imp__sub_00066DB0(ctx, base);
}

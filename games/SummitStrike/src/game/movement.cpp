// Movement speed on the keyboard. The game has three speeds by how far the left stick is over: slow walk, walk, run.
// The movement keys push the stick full over (keyboard.cpp); here, in the pad hook, a stick the keys pushed is
// shortened to the speed asked for:
//   Walk, by default; Run (game_info.cpp key action 1, Shift) full over; Slow Walk (key action 2, Space) shorter.
//   Each Hold or Toggle by the overlay's Movement (Settings::sprint_mode for Run, slow_walk_mode for Slow Walk). Run
//   and Slow Walk end each other.
// A controller's stick is left alone: only a stick at the keys' exact values (each axis 0 or full) is changed.
#include <cmath>
#include <cstdint>

#include "app/app.h"
#include "core/input.h"
#include "core/log.h"

namespace {

// the stick's length for each speed (of full); the game's thresholds unknown yet: tune by feel
constexpr float kWalk = 0.85f, kSlow = 0.50f;  // tested: 60% is a slow walk, 30% in the dead zone
constexpr float kSlowDiagonal = 0.45f;          // each axis of a diagonal slow walk
constexpr uint8_t kRunAction = 1, kSlowAction = 2;  // game_info.cpp, PadTarget::Game

bool Full(int16_t v) { return v == 0 || v == 32767 || v == -32768 || v == -32767; }

// a key's Hold or Toggle (mode 0 or 1): on while held, or switched by each press
struct Mode {
    bool was = false, on = false;
    bool Update(bool held, uint32_t mode) {
        if (mode == 1) {
            if (held && !was) on = !on;
        } else {
            on = held;
        }
        was = held;
        return on;
    }
};
Mode g_run, g_slow;

}  // namespace

void NameEntryPad(int port, input::Pad& pad);  // name_entry.cpp
void KeyIconsPad(int port, const input::Pad& pad);  // key_icons.cpp

// the pad hook (game_info.cpp)
void MovementPad(int port, input::Pad& pad) {
    NameEntryPad(port, pad);
    KeyIconsPad(port, pad);
    if (port != input::KeyboardPort()) return;  // the keyboard's player (Input Devices), port 0 by default
    const app::Settings& s = app::Get();
    bool run_was = g_run.on, slow_was = g_slow.on;
    bool run = g_run.Update(input::ActionHeld(kRunAction), s.sprint_mode);
    bool slow = g_slow.Update(input::ActionHeld(kSlowAction), s.slow_walk_mode);
    // the one switched on last wins
    if (run && slow) {
        if (!run_was) g_slow.on = slow = false;
        else if (!slow_was) g_run.on = run = false;
        else g_slow.on = slow = false;
    }
    if ((pad.lx == 0 && pad.ly == 0) || !Full(pad.lx) || !Full(pad.ly) || run) return;
    // a diagonal no longer than straight, except a slow walk's: each axis there must stay out of the dead zone (each
    // axis 35% did not move), so it is 45% each (64% long, still a slow walk: 60% straight is)
    bool diagonal = pad.lx && pad.ly;
    float reach = 32767.0f * (slow ? (diagonal ? kSlowDiagonal : kSlow) : kWalk * (diagonal ? 0.70710678f : 1.0f));
    auto part = [reach](int16_t v) { return v == 0 ? int16_t(0) : int16_t(v > 0 ? reach : -reach); };
    pad.lx = part(pad.lx);
    pad.ly = part(pad.ly);
}

// Camera keys: first / third person, and the shoulder the third person camera looks over.
//
// First / third person (game_info.cpp key action 3): the game's own debug console command "togglecameraview"
// (registered at 0x41FEA9, handler 0x238E50, no arguments): it posts the game a message (0x6F) with the current view
// (from [0x5B75FC]'s vtable + 0x100) and the game switches it, the same as the Options menu's camera setting.
//
// Shoulder (key action 4): the over the shoulder camera (0x2375B0, thiscall, this = the player's camera) sets itself
// back [0x5AD958] (1.25), right [0x5AD95C] (0.12) and up [0x5AD960] (0.36) of the soldier; with the soldier's flag
// +0x2C8 bit 6 set (leaning left, it seems) it uses -right, over the left shoulder. The swap negates the right offset,
// so both the camera's sides mirror (leaning then mirrors too). The camera keeps its last set up and only works it
// out again when the soldier's state changes (+0x188 the last left flag, +0x189, +0x18A): +0x188 is spoiled for a
// few frames after a swap so it does. The overlay's Shoulder Offsets, Camera Height and Camera Distance add to the
// right, up and back offsets the same way.
//
// Third person in split screen (value 14, off by default): each local player has a camera of their own, kept in
// [[0x5FB690]+0x2F0][0-3], with their view at +0x54 (0 first person, 1 third) and +0x58 / +0x5C (the one shown, the one
// before). The game holds split screen to first person in two places: the camera's creation (0x246080, with more than
// one local player 0 instead of the profile's setting) and the view message (0x2483E0, 0x6F ignored then). GR2's
// developers' "resetCameraView" puts all four in third person: the same is done here with 0x2444D0(1) for
// each camera made in split screen, unless the server's rules say FirstPersonOnly.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "app/app.h"
#include "core/input.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "xdk/hle.h"

namespace {

constexpr uint8_t kViewAction = 3, kShoulderAction = 4;  // game_info.cpp, PadTarget::Game
constexpr uint32_t kCameraBack = 0x005CBFA0;   // float: the third person camera's offset back (1.25)
constexpr uint32_t kCameraRight = 0x005CBFA4;  // float: the third person camera's offset to the right
constexpr uint32_t kCameraUp = 0x005CBFA8;     // float: the third person camera's offset up (0.36)
bool g_left = false;                            // over the left shoulder
int g_redo = 0;                                 // frames the camera is made to work its place out again
constexpr size_t kSplitThird = 14;              // game_info.cpp values: Third Person in Split Screen
bool g_new_camera[4] = {};                      // made by the game since the last frame, its view not looked at yet

}  // namespace

// First / third person in Summit Strike: it has no "togglecameraview" console command, so its steps (GR2 0x238E50)
// are done here with Summit Strike's pieces (found 2026-12-02 by the same calls in other code):
//   msg = 0x1A5CE0(0x6F)                      the game message "camera view" (factory; GR2 0x197D20; id unchanged)
//   msg+0x49 = [0x5D84EC]->slot 0x100()      the local player's index (the receivers compare it with their +0x16C)
//   0x5F0D0(msg, 1)                           a byte parameter (thiscall; GR2 0x58FE0)
//   0x1A48B0(msg, [0x5D8518]->slot 0x48())   the sender (GR2 0x196900)
//   [0x5FB2AC]->slot 0x08(msg, 0)            posted to the game (GR2 [0x5DA03C])
//   --msg+4, at 0 msg->slot 0x68()            let go
static uint32_t ThisCall(X86Context& ctx, uint32_t obj, uint32_t fn, std::initializer_list<uint32_t> args = {}) {
    uint32_t ecx = ctx.ecx;
    ctx.ecx = obj;
    uint32_t r = kernel::CallGuest(ctx, fn, args);
    ctx.ecx = ecx;
    return r;
}
static uint32_t Slot(uint32_t obj, uint32_t slot) { return kernel::R32(kernel::R32(obj) + slot); }

static bool ToggleCameraView(X86Context& ctx) {
    uint32_t views = kernel::R32(0x5D84EC), who = kernel::R32(0x5D8518), queue = kernel::R32(0x5FB2AC);
    if (!views || !who || !queue) return false;
    uint32_t msg = kernel::CallGuest(ctx, 0x1A5CE0, {0x6F});
    if (!msg) return false;
    uint32_t player = ThisCall(ctx, views, Slot(views, 0x100)) & 0xFF;
    kernel::W32(msg + 0x48, (kernel::R32(msg + 0x48) & 0xFFFF00FFu) | (player << 8));
    ThisCall(ctx, msg, 0x5F0D0, {1});
    ThisCall(ctx, msg, 0x1A48B0, {ThisCall(ctx, who, Slot(who, 0x48))});
    ThisCall(ctx, queue, Slot(queue, 0x08), {msg, 0});
    uint32_t refs = kernel::R32(msg + 4) - 1;
    kernel::W32(msg + 4, refs);
    if (!refs) ThisCall(ctx, msg, Slot(msg, 0x68));
    return true;
}

namespace {

uint32_t Method(X86Context& ctx, uint32_t obj, uint32_t slot) {
    X86Context saved = ctx;
    uint32_t r = ThisCall(ctx, obj, Slot(obj, slot));
    ctx = saved;
    return r;
}

// split screen, and the server's rules (0x5D84EC's, as 0x2483E0 reads them) allow third person
bool SplitThirdAllowed(X86Context& ctx) {
    uint32_t game = kernel::R32(0x005D84EC);
    if (!game || int(Method(ctx, game, 0x1F0)) <= 1) return false;  // local players
    if (Method(ctx, game, 0x8C) & 0xFF) {                           // multiplayer
        uint32_t rules = Method(ctx, game, 0x1B8);
        if (rules && ((kernel::R32(rules + 0xBC) >> 18) & 1)) return false;  // FirstPersonOnly
    }
    return true;
}

// player i's camera, 0 without one or without a soldier
uint32_t PlayerCamera(int i) {
    uint32_t world = kernel::R32(0x005FB690), list = world ? kernel::R32(world + 0x2F0) : 0;
    uint32_t cam = list && i >= 0 && i < 4 ? kernel::R32(list + i * 4) : 0;
    return cam && kernel::R32(cam) ? cam : 0;
}

void SetView(X86Context& ctx, uint32_t cam, uint32_t view) {
    X86Context saved = ctx;
    ThisCall(ctx, cam, 0x002444D0, {view});
    ctx = saved;
    kernel::W32(cam + 0x5C, view);  // what a respawn goes back to
}

// each frame: the cameras made since the last put in third person, all of them when the setting changes
void SplitScreenViews(X86Context& ctx) {
    static bool on_was = app::Value(kSplitThird) != 0;
    bool on = app::Value(kSplitThird) != 0, changed = on != on_was;
    bool made = g_new_camera[0] || g_new_camera[1] || g_new_camera[2] || g_new_camera[3];
    on_was = on;
    if (!changed && !(on && made)) return;
    if (!SplitThirdAllowed(ctx)) {
        // one player: nothing to do, a new camera keeps waiting only while the players are still joining
        static int waited = 0;
        if (made && ++waited > 300) {
            waited = 0;
            for (bool& n : g_new_camera) n = false;
        }
        return;
    }
    for (int i = 0; i < 4; i++) {
        uint32_t cam = PlayerCamera(i);
        if (!cam || !(changed || g_new_camera[i])) continue;
        uint32_t view = kernel::R32(cam + 0x54);
        if (view > 1) {  // the death or a scripted camera: once it is over
            g_new_camera[i] = on;
            continue;
        }
        g_new_camera[i] = false;
        if (view != uint32_t(on)) SetView(ctx, cam, on);
        LOGR("gr2: split screen: player %d's camera %08X: view %u -> %u", i + 1, cam, view, kernel::R32(cam + 0x54));
    }
}

// First / Third Person in split screen with the setting on: the keyboard player's camera, switched as the game does
bool ToggleSplitView(X86Context& ctx) {
    if (app::Value(kSplitThird) == 0 || !SplitThirdAllowed(ctx)) return false;
    int port = input::KeyboardPort();
    uint32_t cam = PlayerCamera(port);
    uint32_t view = cam ? kernel::R32(cam + 0x54) : 2;
    if (view <= 1) SetView(ctx, cam, 1 - view);
    LOGR("gr2: split screen: player %d's view %u -> %u", port + 1, view, cam ? kernel::R32(cam + 0x54) : view);
    return true;
}

}  // namespace

// once a frame (hooks.cpp, the frame limiter, on the game's thread)
void CameraFrame(X86Context& ctx) {
    static bool view_was = false, shoulder_was = false;
    bool view = input::ActionHeld(kViewAction), shoulder = input::ActionHeld(kShoulderAction);
    if (view && !view_was) {
        if (!ToggleSplitView(ctx)) {
            X86Context saved = ctx;
            bool sent = ToggleCameraView(ctx);
            ctx = saved;
            LOGR("gr2: camera view toggled%s", sent ? "" : ": not in play (no player or message queue)");
        }
    }
    SplitScreenViews(ctx);
    if (shoulder && !shoulder_was) {
        g_left = !g_left;
        LOGR("gr2: camera over the %s shoulder", g_left ? "left" : "right");
    }
    view_was = view;
    shoulder_was = shoulder;
    // the offset: the game's own, plus the overlay's Shoulder Camera Offset for that side (game_info.cpp values 0
    // right, 1 left), negated for the left; the camera works its place out again when it changes
    static float game_right = 0;
    if (game_right == 0) {
        uint32_t bits = kernel::R32(kCameraRight);
        std::memcpy(&game_right, &bits, 4);
        game_right = std::fabs(game_right);
        if (game_right == 0) game_right = 0.12f;
    }
    float right = (game_right + app::Value(g_left ? 1 : 0)) * (g_left ? -1.0f : 1.0f);
    // Camera Height and Camera Distance (values 5, 6): the game's up and back plus the overlay's, read once as the
    // game set them (0.36 and 1.25 if not yet); the distance kept at least 0.3 m back
    static float game_back = 0, game_up = 0;
    auto read = [](uint32_t a) {
        uint32_t b = kernel::R32(a);
        float f;
        std::memcpy(&f, &b, 4);
        return f;
    };
    if (game_back == 0) game_back = read(kCameraBack) > 0 ? read(kCameraBack) : 1.25f;
    if (game_up == 0) game_up = read(kCameraUp) != 0 ? read(kCameraUp) : 0.36f;
    float back = std::max(game_back + app::Value(6), 0.3f), up = game_up + app::Value(5);
    auto put = [](uint32_t a, float v) {
        uint32_t b = kernel::R32(a), want;
        std::memcpy(&want, &v, 4);
        if (b == want) return;
        kernel::W32(a, want);
        g_redo = 4;  // the camera works its place out again
    };
    put(kCameraRight, right);
    put(kCameraBack, back);
    put(kCameraUp, up);
    if (g_redo > 0) g_redo--;
}

// a player's camera made (thiscall, the player's index and another number)
X86_EXTERN_FUNC(__imp__sub_00246080);
X86_FUNC(sub_00246080) {
    uint32_t player = X86_MEM32(ctx.esp + 4) & 0xFF;
    __imp__sub_00246080(ctx, base);
    if (player < 4) g_new_camera[player] = true;
}

// the over the shoulder camera's set up
X86_EXTERN_FUNC(__imp__sub_00246B30);
X86_FUNC(sub_00246B30) {
    uint32_t cam = ctx.ecx;
    if (g_redo <= 0) {
        __imp__sub_00246B30(ctx, base);
        return;
    }
    X86_MEM8(cam + 0x188) = 0xFF;  // not the flag it had: worked out again
    __imp__sub_00246B30(ctx, base);
    // The move to the new place is a blend (camera + 0x18C: 0x362730 starts it with a duration, 0x362860 runs it;
    // +0x24 the duration, +0x40 the start time, +0x0C the target). Its duration depends on the camera's state, and
    // leaning made the swap slow: a swap's blend is held to kSwapBlend seconds.
    constexpr float kSwapBlend = 0.2f;
    uint32_t blend = cam + 0x18C;
    float now = X86_MEMF32(X86_MEM32(0x005FB2B8) + 0xBC), duration = X86_MEMF32(blend + 0x24);
    static int told = 0;
    if (told < 8) {
        told++;
        LOGR("gr2: shoulder swap blend %.3f s (started %.3f, now %.3f)", duration, X86_MEMF32(blend + 0x40), now);
    }
    if (X86_MEMF32(blend + 0x40) == now && duration > kSwapBlend) {
        X86Context saved = ctx;
        ctx.ecx = blend;
        uint32_t fast;
        std::memcpy(&fast, &kSwapBlend, 4);
        uint32_t now_bits;
        std::memcpy(&now_bits, &now, 4);
        kernel::CallGuest(ctx, 0x0037A310, {blend + 0x0C, fast, now_bits});  // the same target, sooner
        ctx = saved;
    }
}

// Persistent Bodies (Settings::persistent_bodies, the overlay's Off / 32 / 64 / 128 / All): how many dead soldiers stay.
// Summit Strike: the same as Ghost Recon 2's, at its addresses (rule 0x220513.., limits 0x5468F4 / 0x5468F8, time of
// death actor+0x280, the world's update 0x1D3F30). The comments below give GR2's addresses.
//
// The game's rule, in the soldier's update (0x218F80, from [actor]+0xE0 = 0x219260; 0x2190E9..0x2191AC): a dead
// soldier counts the time since death at actor+0x4F0. Once it reaches [0x52AF38] (10 s), 3 s out of view
// ([0x5129A0]; actor+0x4F4 the time unseen, the view test [interface]+0x38 -> +0x38) hide the body; at [0x52AF34]
// (60 s; 10 s for some, actor+0x477) it is hidden even in view. Hiding is [actor+0x28]'s [+0x54](1), called every
// frame from then on. Found by measurement (2026-11-27): bodies stay in the actor list; their death timer rose by the
// time between two F7 snapshots, and the rule reads it.
//
// How bodies are kept (2026-12-03): the game's limits stay its own, and each body kept has its death timer held below
// them (kHeld), so the rule never reaches it. A body let go (past the count, or one a level set out dead) is left to
// age, and the game hides it by its own rule. Before, the limits were put out of reach and the bodies let go were
// hidden here by the same [+0x54](1) call: that did nothing (the training grounds' five, logged out of view with the
// call made every frame, stayed). The timer is read only by the rule (0x219105..0x219159; the other uses set it).
//
// The world's update 0x1C6010 (ecx = world + 4) walks the actors: [world+0x164], next [actor+0xC4], to world+0x1C4;
// on the interface at actor+0x1C [+0x50] human, [+0x40] dead (0x1F69D0: actor+0x284, the time of death, != FLT_MAX).
// Not covered: on missions whose enemies respawn (the first solo mission) the game reuses a dead soldier's object for
// the next enemy every 10 s, and the body goes with it (log: the same three objects died again and again).
#include <algorithm>
#include <chrono>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "xdk/hle.h"


namespace {

constexpr uint32_t kLimitInView = 0x5468F4;  // float, 60 s: hidden even in view
constexpr uint32_t kLimitUnseen = 0x5468F8;  // float, 10 s: hidden once 3 s out of view
constexpr uint32_t kDeathTimer = 0x4F0;      // actor: seconds since death, the rule's
constexpr uint32_t kTimeOfDeath = 0x280;     // actor: != 0 once dead (a respawning team's waiting soldiers have 0)
constexpr float kHeld = 5.0f;                // a kept body's timer, under both limits

uint32_t VCall(X86Context& ctx, uint32_t obj, uint32_t slot, std::initializer_list<uint32_t> args = {}) {
    uint32_t fn = kernel::R32(kernel::R32(obj) + slot);
    uint32_t ecx = ctx.ecx;
    ctx.ecx = obj;
    uint32_t r = kernel::CallGuest(ctx, fn, args);
    ctx.ecx = ecx;
    return r;
}

void SetFloat(uint32_t at, float f) {
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    if (kernel::R32(at) != bits) kernel::W32(at, bits);
}

float Float(uint32_t at) {
    uint32_t bits = kernel::R32(at);
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

uint64_t NowMs() {
    return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count());
}

// Bodies no fight made: soldiers a level sets out dead. The training grounds' range has five that die 5.0 s and
// 10.0 s after the level's soldiers appear, every load (log, 2026-12-03): the game hid them out of the way, and with
// Persistent Bodies they stayed by the tables. Dead within kStagedMs of first being seen, or never seen alive: let go.
constexpr uint64_t kStagedMs = 12000;

void Bodies(X86Context& ctx, uint32_t world) {
    uint32_t keep = app::Get().persistent_bodies;
    static uint32_t told = ~0u;
    if (keep != told) {
        told = keep;
        LOGR("gr2: persistent bodies %s", !keep ? "off (the game's own)" : keep == app::kBodiesAll ? "all" : "kept");
        if (keep && keep != app::kBodiesAll) LOGR("gr2: persistent bodies: %u kept", keep);
    }
    SetFloat(kLimitInView, 60.0f);  // the game's own, always (an older build put them out of reach)
    SetFloat(kLimitUnseen, 10.0f);

    struct Seen {
        uint64_t first;   // first seen in the list, or alive again (ms)
        uint64_t died;    // when first seen dead (ms)
        bool alive_seen;  // seen alive
        bool dead;
        bool staged;      // dead with no fight: let go
        uint32_t frame;
    };
    static std::unordered_map<uint32_t, Seen> seen;
    static uint32_t frame = 0, last_world = 0, lines = 0;
    frame++;
    if (world != last_world) seen.clear(), last_world = world;
    uint64_t now = NowMs();
    struct Body {
        uint32_t actor;
        uint64_t died;
    };
    static std::vector<Body> kept;
    kept.clear();
    uint32_t end = world + 0x1C4, n = 0;
    for (uint32_t a = kernel::R32(world + 0x164); a && a != end && n < 4096; a = kernel::R32(a + 0xC4), n++) {
        uint32_t i = a + 0x1C;
        if (!(VCall(ctx, i, 0x50) & 0xFF)) continue;  // human soldiers only
        bool dead = (VCall(ctx, i, 0x40) & 0xFF) && kernel::R32(a + kTimeOfDeath);
        Seen& s = seen.try_emplace(a, Seen{now, 0, false, false, false, frame}).first->second;
        s.frame = frame;
        if (!dead) {
            if (s.dead) s.first = now;  // alive again: an object reused for a new soldier
            s.alive_seen = true, s.dead = false, s.staged = false;
            continue;
        }
        if (!s.dead) {
            s.dead = true, s.died = now;
            s.staged = !s.alive_seen || now - s.first < kStagedMs;
            if (keep && lines++ < 100)
                LOGR("gr2: bodies: %08X dead, %.1f s after first seen: %s", a, (now - s.first) / 1000.0,
                     s.staged ? "set out by the level, left to the game's rule" : "kept");
        }
        if (keep && !s.staged) kept.push_back({a, s.died});
    }
    // past the count: the oldest let go (left to age: the game hides each once out of view)
    if (keep != app::kBodiesAll && kept.size() > keep) {
        std::sort(kept.begin(), kept.end(), [](const Body& x, const Body& y) { return x.died > y.died; });
        kept.resize(keep);
    }
    for (const Body& b : kept)
        if (Float(b.actor + kDeathTimer) > kHeld) SetFloat(b.actor + kDeathTimer, kHeld);
    if (frame % 600 == 0)
        for (auto it = seen.begin(); it != seen.end();) it = it->second.frame != frame ? seen.erase(it) : std::next(it);
}

}  // namespace

X86_EXTERN_FUNC(__imp__sub_001D3F30);
X86_FUNC(sub_001D3F30) {
    uint32_t world = ctx.ecx;
    __imp__sub_001D3F30(ctx, base);
    X86Context saved = ctx;
    Bodies(ctx, world);
    ctx = saved;
}

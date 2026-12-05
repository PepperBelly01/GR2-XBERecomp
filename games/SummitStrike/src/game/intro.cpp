// Skip Intros (the overlay's option): the boot movies end at once.
// The boot screen (vtable 0x53C410, made by 0x2F2A60) plays d:\video\logoubi.xmv, logoredstorm.xmv, then the intro
// for the region, then esrb.xmv (the ESRB notice; esrb_european.xmv in Europe; table at 0x5B132C), then the title.
// Its per frame update (0x2F31E0, vtable entry 45) updates its movie player (at +0xA8) and, once the player's "playing" byte (player +0x88, screen +0x130) is clear,
// moves to the next movie (0x2F3080 / 0x2F2D00), as a skip by button press does. The player clears that byte itself
// when the XMV decoder reports the end (0x2EC96E).
// With the setting on, the byte is cleared before each update for the first four movies the screen plays: each ends
// on its first frame. Later movies (the attract mode's) play as usual.
#include "app/app.h"
#include "core/log.h"
#include "xdk/hle.h"

namespace {
constexpr int kBootMovies = 4;  // logoubi, logoredstorm, intro, esrb (the ESRB notice is a movie too)
constexpr uint32_t kPlaying = 0x114;  // GR2 0x130 (Summit Strike: the screen is 0x1C smaller before it, 0x3041F0)
int g_skipped = 0;
}  // namespace

X86_EXTERN_FUNC(__imp__sub_003041F0);
X86_FUNC(sub_003041F0) {
    uint32_t screen = ctx.ecx;
    if (app::Get().skip_intros && g_skipped < kBootMovies && X86_MEM8(screen + kPlaying)) {
        X86_MEM8(screen + kPlaying) = 0;
        g_skipped++;
        LOGR("intro: skipped boot movie %d", g_skipped);
    }
    __imp__sub_003041F0(ctx, base);
}

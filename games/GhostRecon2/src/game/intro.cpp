// Skip Intros (the overlay's option): the boot movies end at once.
// The boot screen (vtable 0x53C410, made by 0x2F2A60) plays d:\video\logoubi.xmv, logoredstorm.xmv, then the intro
// for the region, then esrb.xmv (the ESRB notice; esrb_european.xmv in Europe; table at 0x5B132C), then the title.
// Its per frame update (0x2F31E0, vtable entry 45) updates its movie player (at +0xA8) and, once the player's "playing" byte (player +0x88, screen +0x130) is clear,
// moves to the next movie (0x2F3080 / 0x2F2D00), as a skip by button press does. The player clears that byte itself
// when the XMV decoder reports the end (0x2EC96E).
// With the setting on, the byte is cleared before each update for the first four movies the screen plays: each ends
// on its first frame. Later movies (the attract mode's) play as usual.
// On a first start the game copies its sound banks to the Z: cache on a thread of its own (0x2D6A00: 0x2D6990 copies
// each bank, then the thread ends) while the boot movies play. Skipped while it still copies, the title screen
// tears the copier down mid copy: "XBAudioHeap: Unable to copy" and a crash. So the movies are skipped only once the
// copy is done; until then they play (a few seconds, only the first time).
#include <atomic>

#include "app/app.h"
#include "core/log.h"
#include "xdk/hle.h"

namespace {
constexpr int kBootMovies = 4;  // logoubi, logoredstorm, intro, esrb (the ESRB notice is a movie too)
constexpr uint32_t kPlaying = 0x130;
int g_skipped = 0;
std::atomic<bool> g_copying{false};  // the sound bank copy thread is in 0x2D6990
bool g_waited = false;
}  // namespace

X86_EXTERN_FUNC(__imp__sub_002D6990);
X86_FUNC(sub_002D6990) {
    g_copying = true;
    LOGR("intro: sound cache copy started");
    __imp__sub_002D6990(ctx, base);
    LOGR("intro: sound cache copy done");
    g_copying = false;
}

X86_EXTERN_FUNC(__imp__sub_002F31E0);
X86_FUNC(sub_002F31E0) {
    uint32_t screen = ctx.ecx;
    if (app::Get().skip_intros && g_skipped < kBootMovies && X86_MEM8(screen + kPlaying)) {
        if (g_copying) {
            if (!g_waited) LOGR("intro: boot movie %d plays on while the sound cache copies", g_skipped + 1);
            g_waited = true;
        } else {
            X86_MEM8(screen + kPlaying) = 0;
            g_skipped++;
            LOGR("intro: skipped boot movie %d", g_skipped);
        }
    }
    __imp__sub_002F31E0(ctx, base);
}

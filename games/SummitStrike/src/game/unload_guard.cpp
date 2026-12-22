// A crash as a mission unloads (player report 2026-12-21, v1.5: write to guest 01A28388 in 0x360BF0, 1.3 s after the
// game left the mission for the menus; four exits before it were fine). The game's own bug, Summit Strike only.
//
// 0x360BF0 (thiscall, no arguments) ends a vehicle's GroundVehicleGetUnstuckBehavior: it puts the settings it saved back
// into the vehicle's movement ([[this+0x14]+0x9C], +0x50..+0x159) and marks itself done ([this+0x48] = 0).
// The vehicle's teardown, 0x18D1C0 (thiscall, no arguments), deletes that movement at 0x18D207, leaves the pointer as it
// was, then releases the behaviours at +0xB8, +0xBC and +0xC0. With the behaviour still active the settings go into
// memory just deleted: unseen while its pages are there, a crash once the game's heap has given them back.
//
// So while a vehicle is being torn down its behaviour only gets marked done, as the game does itself when there is no
// movement. The check for memory gone stays for any other way there.
#include <cstdint>

#include "core/log.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

namespace {
thread_local uint32_t t_teardown = 0;  // the vehicle 0x18D1C0 is deleting on this thread

bool Gone(uint32_t a, uint32_t n) { return !mem::IsCommitted(a) || !mem::IsCommitted(a + n - 1); }
}  // namespace

X86_EXTERN_FUNC(__imp__sub_0018D1C0);
X86_EXTERN_FUNC(__imp__sub_00360BF0);

X86_FUNC(sub_0018D1C0) {
    uint32_t outer = t_teardown;  // a teardown can delete another
    t_teardown = ctx.ecx;
    __imp__sub_0018D1C0(ctx, base);
    t_teardown = outer;
}

X86_FUNC(sub_00360BF0) {
    uint32_t self = ctx.ecx;
    uint32_t object = X86_MEM32(self + 0x14);
    if (object) {
        bool teardown = object == t_teardown;
        bool gone = Gone(object + 0x9C, 4);
        uint32_t target = gone ? 0 : X86_MEM32(object + 0x9C);
        if (teardown || gone || (target && Gone(target, 0x15A))) {
            static int told = 0;
            if (told < 20) {
                told++;
                LOGR("gr2: unload guard: %08X's object %08X, target %08X: %s, nothing put back", self, object, target,
                     teardown ? "being deleted" : "memory gone");
            }
            X86_MEM8(self + 0x48) = 0;
            ctx.esp += 4;  // ret
            return;
        }
    }
    __imp__sub_00360BF0(ctx, base);
}

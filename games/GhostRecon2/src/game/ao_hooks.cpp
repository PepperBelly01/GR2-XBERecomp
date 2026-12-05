// Ambient occlusion placed by the game's own renderer (2026-11-27), instead of by the SDK's draw pattern rules, which
// smoke, grass, foliage, water passes and the muzzle flash each fooled in turn.
// The view renderer 0x550A0 (from 0x57A29; found from the draws' call stacks on F9) draws a frame's view by calls in a
// fixed order. Marked in an F9 trace (user, one frame in play):
//   5B4B0 -, ABD20 the sky and the world (and the shadow / reflection passes), 5AD50 -, ACCA0 the water passes, the
//   grass and foliage, 5AD90 -, AD410 -, 5ADC0 the particles (u11: smoke, dust, rain), 54FD0 / B3650 / 5B870 -,
//   5BDE0 the post effects (glow); the HUD after the view.
// So the world is done when 0x5ADC0 starts: AO is worked out there from the finished depth (OcclusionBegin), its
// particles held and drawn into the smoke mask, and laid under them when it ends (OcclusionEnd). Around the whole
// view the SDK's rules stand aside (WorldBegin / WorldEnd; WorldEnd runs AO if 0x5ADC0 never came). Frames drawn
// without this renderer (menus, some cutscenes) keep the rules. F9 traces show '[view]' and '[effects]'.
#include "xdk/d3d8.h"
#include "xdk/hle.h"

X86_EXTERN_FUNC(__imp__sub_000550A0);
X86_FUNC(sub_000550A0) {
    d3d::TraceMark("view");
    d3d::WorldBegin();
    __imp__sub_000550A0(ctx, base);
    d3d::WorldEnd();
    d3d::TraceMark("/view");
}

X86_EXTERN_FUNC(__imp__sub_0005ADC0);
X86_FUNC(sub_0005ADC0) {
    d3d::TraceMark("effects");
    d3d::OcclusionBegin();
    __imp__sub_0005ADC0(ctx, base);
    d3d::OcclusionEnd();
    d3d::TraceMark("/effects");
}

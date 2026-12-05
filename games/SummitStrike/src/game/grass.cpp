// Summit Strike: the blade draw 0x27D5A0, cell picker 0x27C810, cell pass 0x27CDA0 (GR2 0x26CE80 / 0x26C080 / 0x26C6A0);
// the grass object's fields and its types' are as GR2's (checked 2026-12-02). Addresses below in comments are GR2's.
// Grass Distance (game_info.cpp value 3): how far out the grass is drawn, as a multiple of the level's own. AO pops
// in with the grass, so a short reach showed as a ring of AO following the player (user, 2026-11-21).
// The grass object (built at 0x26EF..) keeps the level's grass distance at +0x218 (from the level data, 0x26E858)
// and a multiplier at +0x21C. Each frame its draw (0x26DFF0) calls 0x26C080, which sets the multiplier to 1 and picks
// the grid cells to visit around the camera from +0x218 alone, then the cell pass (0x26C6A0) draws the cells nearer
// than +0x218 * +0x21C (0x26CBBB), the fade toward the edge scaled by +0x21C too (0x26B889). So: +0x218 scaled while
// 0x26C080 picks the cells (then put back, nothing compounds), and the multiplier set to the same multiple after it.
// (The tuning value grassdistalpha, 10, is not the reach: only cells within it get the second alpha pass.)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "xdk/hle.h"

// The grass's ground heights: a grid of (cols + 1) x (rows + 1) floats at [grass+0xF8] (cols [+0x3C], rows [+0x40];
// x = 115.15 - 3 col, y = -125.36 + 3 row on mission 2), each blade's height blended from its cell's four corners
// (0x26DACE..; the blade program 2087DB5BEF91BBC1 adds no height, it only sways the tops and fades the blades out).
// Two flaws in it show once Grass Distance reaches cells past the level's own reach:
// - Holes: the level's file has points at -200 among real heights of a few metres (mission 2: 75x90, -200 .. 18.8 m,
//   single points and clusters; another map 256x256 with 34443, half the grid): ground with no grass, it seems. A
//   cell touching one blends its blades toward it: the streaks into the sky at Grass Distance 3.5x and up, one spot
//   per map (user, 2026-11-26/27; a key leaving the blade draw out took them too, so grass). Filling the holes from their neighbours
//   stopped the streaks but made up ground over them (grass floating over a dip at 1x, user: gone with this change). The cells
//   touching a hole now lose their grass instead.
// - The edges: the load sets every point to a placeholder ([0x530F08], -999; 0x26EA07) and reads only cols x rows
//   from the file (0x26EE25), so the last column and row keep it (the flags' last column is copied over, 0x26EB66, the
//   heights' never). Those points are made holes too (the Xbox draws no grass there).
// Done once per grid: the far corner is never read from the file, so while it is the placeholder the grid (a new
// level's too) is not yet fixed.
static float Height(uint32_t a) {
    uint32_t b = kernel::R32(a);
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

static void FixGrassHeights(uint32_t grass) {
    uint32_t heights = kernel::R32(grass + 0xF8), cols = kernel::R32(grass + 0x3C), rows = kernel::R32(grass + 0x40);
    if (!heights || !cols || !rows || cols > 4096 || rows > 4096) return;
    uint32_t placeholder = kernel::R32(0x54EFC4), stride = cols + 1;
    auto at = [&](uint32_t c, uint32_t r) { return heights + (r * stride + c) * 4; };
    if (kernel::R32(at(cols, rows)) != placeholder) return;
    // The edge points are made holes (-200): the cells of the last column and row lose their grass, a bare strip, as
    // on the Xbox (user checked the night map there, 2026-11-30). Copying the inner heights flat, or continuing their
    // slope, or taking an overlapping grid's ground all left grass floating a little over the slope (user screenshots).
    constexpr float kHole = -199.0f;
    const float edge_h = -200.0f;
    uint32_t edge_bits, edges = 0;
    std::memcpy(&edge_bits, &edge_h, 4);
    for (uint32_t r = 0; r <= rows; r++)
        for (uint32_t c = 0; c <= cols; c++) {
            if ((c < cols && r < rows) || kernel::R32(at(c, r)) != placeholder) continue;
            kernel::W32(at(c, r), edge_bits);
            edges++;
        }
    // a cell touching a hole has no ground for grass: its density ([grass+0xF4] per point, word +2: the cell pass
    // skips cells where it is 0, 0x26C72C) cleared, its heights left as the level made them
    uint32_t flags = kernel::R32(grass + 0xF4), holes = 0, cleared = 0;
    for (uint32_t r = 0; r <= rows; r++)
        for (uint32_t c = 0; c <= cols; c++)
            if (Height(at(c, r)) <= kHole) holes++;
    for (uint32_t r = 0; flags && r < rows; r++)
        for (uint32_t c = 0; c < cols; c++) {
            if (Height(at(c, r)) > kHole && Height(at(c + 1, r)) > kHole && Height(at(c, r + 1)) > kHole &&
                Height(at(c + 1, r + 1)) > kHole)
                continue;
            uint32_t a = flags + (r * stride + c) * 4;
            uint32_t v = kernel::R32(a);
            if (!(v >> 16)) continue;  // no grass there anyway
            kernel::W32(a, v & 0xFFFF);
            cleared++;
        }
    static int told = 0;
    if (told++ < 8)
        LOGR("gr2: grass heights %ux%u: %u holes (-200), grass taken off %u cells touching them; %u edge points made holes "
             "(holes: their cells bare, as on the Xbox)",
             cols, rows, holes, cleared, edges);
}

// The grass is drawn without fog (its program has no fog output, the draw's fog is off): the game fades the blades
// out (alpha, c7 = (end, 2 / end, end / 2, sway): from end / 2 to end) before its world fog matters. Past 4x the end
// went beyond the fog's (mission 2's rain: 50 .. 115 m) and far grass showed sharp through the haze (user,
// 2026-11-27). So the multiple is held to where the blades are gone by the fog's end: the world programs' fog range
// is c13 (hardware, x start, y end; still loaded when the grass draws), the grass's fade per 1x from its c7 as last
// drawn (end / the multiple it was drawn with). Clear weather's fog ends far out and leaves the multiple alone.
// The per-1x end is taken inside the blade draw (0x26CE80: this object's c7 and multiplier, the same frame): read
// at 0x26C080 from whatever drew last, it flipped between capped and not every frame (log; user, 2026-11-27).
// The blades go well before the fade's end (alpha test 0xC8 of the fade), so the end is let past the fog's by
// kPastFog: on the second rainy map (fog end 150 m, 40 m per 1x) 4.75x was right and 5x showed through (user).
#include "xdk/d3d8.h"
static float g_fade_per = 0;  // the grass's fade end at 1x, metres (0: not seen yet)
static float FogCap(float k) {
    constexpr float kPastFog = 1.27f;
    float c13[4];
    d3d::VertexConstant(13, c13);
    float want = k;
    if (g_fade_per > 0 && c13[1] > c13[0] && c13[0] >= 0)
        k = std::clamp(c13[1] * kPastFog / g_fade_per, 1.0f, k);
    static float told = -1;
    if (k != want && std::fabs(k - told) > 0.25f) {
        told = k;
        LOGR("gr2: grass held to %.2fx of %.2fx: fog end %.0f m, fade %.1f m per 1x", k, want, c13[1], g_fade_per);
    }
    return k;
}

// the blade draw (thiscall, one argument, ret 4): it loads c7 for each grass type (0x26B800, from the multiplier
// [+0x21C]), so after it c7 and the multiplier are this frame's
// The cells built and drawn reach +0x218 * +0x21C (0x26CBBB), but a blade is gone well before its fade's end: alpha
// = (end - distance) / (end / 2) under the alpha test 0xC8 (0.78), so nothing shows past 0.61 x the end. The cells
// past that were built blade by blade by the game for nothing: at 6.35x on the third mission's start 850k vertices a
// frame, the game's own code ~22 ms, 32 FPS (run_perf; user, 2026-11-27). So during the draw the reach is held to
// kSeen x the longest fade end of the object's grass types ([grass + i x 0x1C + 0xB4] x the multiple, i < 3 with
// [+0xA0] set; c7.x = that for the type being drawn), and put back after it.
constexpr float kSeen = 0.62f;
static uint32_t g_draw_grass = 0;  // the grass object whose reach is held during its draw (0: none)
static float g_draw_reach = 0;     // ... its own reach, put back after the draw

static float LongestFade(uint32_t grass) {  // the grass types' fade end at 1x, the longest
    float best = 0;
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t t = grass + i * 0x1C;
        if (!kernel::R32(t + 0xA0)) continue;
        uint32_t b = kernel::R32(t + 0xB4);
        float f;
        std::memcpy(&f, &b, 4);
        if (f > best && f < 10000) best = f;
    }
    return best;
}


void GrassBuilderBegin(X86Context& ctx, uint32_t grass);  // grass_builder.cpp
void GrassBuilderEnd(X86Context& ctx);
X86_EXTERN_FUNC(__imp__sub_0027D5A0);
X86_FUNC(sub_0027D5A0) {
    uint32_t grass = ctx.ecx;
    // Fog. The blade program writes no fog and the draw has it off: the game fades the blades out before its fog
    // matters, but past 1x they stood crisp in the fog over fogged ground (user screenshots, 2026-11-29). Fading their
    // alpha by the fog only let the half fogged ground show through (still too clear). The SDK fogs the draw by view
    // depth instead (d3d::FogByDepth), with the world's fog: c13 as still loaded here (x start, y end, metres: 50..150 on
    // the misty map; each object's draw loads it rescaled to its own size, the world's flat draws and the grass at 1),
    // in the fog colour as set.
    float fog[4];
    d3d::VertexConstant(13, fog);
    bool fogged = fog[1] > fog[0] && fog[0] >= 0;
    if (fogged) {
        uint32_t colour = d3d::RenderState(138);  // gpu::kRsFogColor
        d3d::FogByDepth(true, fog[0], fog[1], colour);
        static int told = 0;
        if (told++ < 3) LOGR("gr2: grass fogged by depth %.0f..%.0f m, colour %08X", fog[0], fog[1], colour);
    }
    GrassBuilderBegin(ctx, grass);  // grass_builder.cpp: the blades built natively (GR2_GRASS=game: the game's)
    __imp__sub_0027D5A0(ctx, base);
    GrassBuilderEnd(ctx);
    if (fogged) d3d::FogByDepth(false);
    float c7[4], m = X86_MEMF32(grass + 0x21C);
    d3d::VertexConstant(96 + 7, c7);
    if (m > 0 && c7[0] > 0 && std::fabs(c7[2] * 2 - c7[0]) < 0.01f * c7[0]) g_fade_per = c7[0] / m;
    if (g_draw_grass == grass) {  // the reach put back
        X86_MEMF32(grass + 0x218) = g_draw_reach;
        g_draw_grass = 0;
    }
    static int told = 0;
    if (told < 4 && g_fade_per > 0) {
        told++;
        LOGR("gr2: grass fade per 1x: %.1f m measured (c7), %.1f m longest of the types", g_fade_per, LongestFade(grass));
    }
}

X86_EXTERN_FUNC(__imp__sub_0027C810);
X86_FUNC(sub_0027C810) {
    uint32_t grass = ctx.ecx;
    FixGrassHeights(grass);
    if (g_draw_grass) {  // a draw that never came: its reach put back first
        X86_MEMF32(g_draw_grass + 0x218) = g_draw_reach;
        g_draw_grass = 0;
    }
    float k = std::clamp(app::Value(3), 1.0f, 8.0f);
    k = FogCap(k);
    float reach = X86_MEMF32(grass + 0x218);
    float fade = LongestFade(grass), seen = fade > 0 ? std::min(reach, kSeen * fade) : reach;
    X86_MEMF32(grass + 0x218) = seen * k;  // the cells picked around the camera
    __imp__sub_0027C810(ctx, base);
    X86_MEMF32(grass + 0x218) = seen;  // the cell pass's reach during the draw (x the multiple)
    X86_MEMF32(grass + 0x21C) = k;
    g_draw_grass = grass;
    g_draw_reach = reach;
    static float told_seen = -1;
    if (told_seen != seen) {
        told_seen = seen;
        LOGR("gr2: grass cells held to %.1f m of reach %.1f m per 1x (blades gone past %.2f x the fade end %.1f m)", seen,
             reach, kSeen, fade);
    }
    static float told = -1;
    if (told != k) {
        told = k;
        LOGR("gr2: grass reach %.1f x %.2f (= %.1f m)", reach, k, reach * k);
    }
}

// Grass near the player came and went as the camera turned, above 2x (mission 1's fence; user, 2026-11-30). The cell
// pass (0x26C6A0, thiscall, the grass object) marks the lines worth drawing in flags bit 2: row r's in point (0, r) at
// the row's end, set when the row has a visible cell (0x26CDD6), then column c's in point (c, 0) from the near bits
// (0x26CE16..). Point (0, 0) is both: column 0's mark overwrites row 0's. While the window around the camera stays
// clear of column 0 this never shows; once Grass Distance takes it to the grid's first column, row 0's grass is drawn
// or skipped by whether column 0 has near cells, which the view decides (log: every visible cell on screen left
// unmarked was in row 0, mark point 0; blades 480 <-> 80). After the pass row 0's mark is set again when the row has a
// visible cell in the window (set for either line: the draw still tests each cell's own bits).
X86_EXTERN_FUNC(__imp__sub_0027CDA0);
X86_FUNC(sub_0027CDA0) {
    uint32_t g = ctx.ecx;
    __imp__sub_0027CDA0(ctx, base);
    uint32_t fl = kernel::R32(g + 0xF4), cols = kernel::R32(g + 0x3C);
    int32_t c0 = int32_t(kernel::R32(g + 4)), c1 = int32_t(kernel::R32(g + 8)), r0 = int32_t(kernel::R32(g + 0xC));
    if (!fl || r0 != 0 || c0 < 0 || c1 >= int32_t(cols) || cols > 4096) return;
    for (int32_t c = c0; c <= c1; c++)
        if (kernel::R32(fl + c * 4) & 1) {
            kernel::W32(fl, kernel::R32(fl) | 4);
            return;
        }
}

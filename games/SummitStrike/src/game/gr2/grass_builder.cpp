// The grass's blades built natively (performance: at Grass Distance 6.35x on the third mission's start the game's own
// blade builder, 0x26CE80, took 11-14 ms of a 24-27 ms frame; run_perf, user, 2026-11-27).
//
// 0x26CE80 (thiscall, the grass object, one argument, ret 4) sets the states up, then for each of two passes (0x26B730)
// walks the grid outer x inner (rows or columns first by the view's way, 0x26D483..0x26D52C) and for each grass type
// set (0x26B800, then its texture) writes, when the outer line is marked (flags bit 2 of its first point), the blades
// of each seen cell (pass 0: bit 0, pass 1: bit 1) into push buffer blocks of 100 (BeginPush 0x7D5 dwords: 0x417FC 8,
// 0x40001818 + count x 5 << 20, 20 dwords a blade, 0x417FC 0; EndPush), then puts the states back.
// Here the game still does all of that but the blades: the line marks are hidden from it during the call, and at the
// point it would have written a line (after the type's texture: the next 0x26B800 / 0x26B730, or the 0x191250 after
// the loops) the line's blades are made natively. Each blade is worked out as 0x26D704..0x26DED3 does, in the same
// single precision operations in the same order, so the blades are bit for bit the game's (GR2_GRASS=compare). They are drawn
// gathered by type (Emit, Due): 3 to 7 draws a frame instead of ~1000. Result: 32 -> 82-90 FPS where it was worst.
// Launch setting GR2_GRASS=game: the game's own builder; =compare: a frame in every 600 built both ways and compared.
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
#include <unordered_map>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

namespace {

constexpr uint32_t kRandWords = 0x5DB2E0;   // 256 dwords: a cell's random start
constexpr uint32_t kRandFloats = 0x5DB6E0;  // 256 floats: a blade's offsets and turn
constexpr uint32_t kHalf = 0x50FF68, kOne = 0x50FF64, kTurn = 0x5182A8;
constexpr uint32_t kBatch = 100;  // blades a block (0x26DDB0)
constexpr uint32_t kBladeDwords = 20;

float F(uint32_t a) {
    uint32_t b = kernel::R32(a);
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}
uint32_t U(float f) {
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

bool g_native = true;     // (compared bit for bit: MATCH, 41958 blades; user, 2026-11-27)
bool g_compare_ask = false;
bool g_on = false;        // inside 0x26CE80, the builder ours
bool g_compare = false;   // ... this call compared, not replaced
uint32_t g_ebp = 0, g_grass = 0;
bool g_pending = false;   // a line's blades due at the next point
uint32_t g_p_pass = 0, g_p_type = 0, g_p_outer = 0;
std::vector<uint8_t> g_marked;    // the line marks (flags bit 2) as the cell pass left them
std::vector<uint32_t> g_expect;   // compare: the native blocks
std::vector<uint32_t> g_actual;   // compare: the game's blocks (d3d::CapturePushes)
std::vector<uint32_t> g_blades;   // one line's blades
uint32_t g_lines = 0, g_total = 0;

// the blades of one line (pass, type, outer) as the game builds them; false: the line is not marked (no block at all)
bool Blades(std::vector<uint32_t>& out) {
    out.clear();
    uint32_t ebp = g_ebp, g = g_grass, pass = g_p_pass, t = g_p_type, outer = g_p_outer;
    bool by_col = (kernel::R32(ebp + 8) >> 24) != 0;  // [ebp+0x0B]: the outer loop is the columns
    int32_t start = int32_t(kernel::R32(ebp - 0x7C)), end = int32_t(kernel::R32(ebp - 0x6C)),
            step = int32_t(kernel::R32(ebp - 0x90));
    uint32_t cols = kernel::R32(g + 0x3C), stride = cols + 1, flags = kernel::R32(g + 0xF4), hts = kernel::R32(g + 0xF8);
    uint32_t mark = by_col ? outer : stride * outer;
    if (mark >= g_marked.size() || !g_marked[mark]) return false;
    uint32_t type = g + t * 0x1C;
    bool one = kernel::R32(type + 0xA0) == 1;
    uint32_t shape = g + (one ? 0xFC : 0x10C), words = g + (one ? 0x108 : 0x1CC), shapes = one ? 1 : 16;
    uint32_t per = kernel::R32(g + 0x214);
    float width = F(type + 0xA8), height = F(type + 0xAC), khalf = F(kHalf), kone = F(kOne), kturn = F(kTurn);
    float m4C = F(g + 0x4C), m50 = F(g + 0x50), m54 = F(g + 0x54), m58 = F(g + 0x58), m5C = F(g + 0x5C), m60 = F(g + 0x60);
    float m64 = F(g + 0x64), m68 = F(g + 0x68), m6C = F(g + 0x6C);
    float m70 = F(g + 0x70), m74 = F(g + 0x74), m7C = F(g + 0x7C), m80 = F(g + 0x80), m88 = F(g + 0x88), m8C = F(g + 0x8C);
    (void)m54, (void)m60, (void)m6C;
    const float* T = static_cast<const float*>(kernel::HostPtr(kRandFloats));
    const uint32_t* R = static_cast<const uint32_t*>(kernel::HostPtr(kRandWords));
    const float* H = static_cast<const float*>(kernel::HostPtr(hts));
    const uint32_t* FL = static_cast<const uint32_t*>(kernel::HostPtr(flags));
    const float* S = static_cast<const float*>(kernel::HostPtr(shape));
    const uint32_t* W = static_cast<const uint32_t*>(kernel::HostPtr(words));
    for (int32_t inner = start; inner != end; inner += step) {
        uint32_t col = by_col ? outer : uint32_t(inner), row = by_col ? uint32_t(inner) : outer;
        uint32_t pt = row * stride + col, v = FL[pt];
        if (!((pass ? v >> 1 : v) & 1)) continue;
        float fx = float(col), fz = float(row);
        uint32_t rnd = R[((cols * row + col) * (t + 1)) & 0xFF];
        uint32_t alpha_byte = (v >> 8) & 0xFF, dens = (v >> 16) & 0xFFFF;
        dens >>= (t * 4) & 31;
        uint32_t n = ((dens & 0xF) >> ((v >> 4) & 3)) * per;
        float X0 = (m58 * fz + m4C * fx) + m64;
        float Y0 = (m50 * fx + m5C * fz) + m68;
        if (!n) continue;
        uint32_t half = n >> 1, a = ~rnd, j = pt + cols + 1;
        for (uint32_t i = 0; i < n; i++, a++) {
            float u = T[a & 0xFF], w2 = T[(rnd + i) & 0xFF];
            float ox = (u * m58 + w2 * m4C) + m64 * 0.0f;
            float oy = (u * m5C + w2 * m50) + m68 * 0.0f;
            float baseY = oy + Y0;
            float r = T[i & 0xFF] * kturn;
            uint32_t idx = i % shapes;
            float w = width * khalf;
            float baseX = ox + X0;
            float ns1 = (0.0f - S[idx * 3 + 1]) * w;
            float s0w = S[idx * 3] * w;
            float z0 = w * 0.0f;
            float rm = r - z0;
            float p1y = baseY - s0w, p1x = baseX - ns1;
            float p2x = ns1 + baseX, p2y = s0w + baseY;
            float rz = z0 + r;
            float g1x = (m7C * p1y + m70 * p1x) + m88;
            float g1z = (m74 * p1x + m80 * p1y) + m8C;
            float f1x = g1x - fx, f1z = g1z - fz;
            float h1 = ((H[pt + 1] * f1x + H[pt] * (kone - f1x)) * (kone - f1z)) +
                       ((H[j + 1] * f1x + H[j] * (kone - f1x)) * f1z);
            float g2x = (m7C * p2y + p2x * m70) + m88;
            float g2z = (p2y * m80 + p2x * m74) + m8C;
            float f2x = g2x - fx, f2z = g2z - fz;
            float h2 = ((H[pt + 1] * f2x + (kone - f2x) * H[pt]) * (kone - f2z)) +
                       ((H[j + 1] * f2x + (kone - f2x) * H[j]) * f2z);
            float z1 = rm + h1, z2 = rz + h2;
            float top2 = (height + h2) + rz, top1 = (height + h1) + rm;
            uint32_t a8 = (i > half && pass == 1) ? alpha_byte : 0xFF;
            uint32_t A = a8 << 23, dw = W[idx];
            uint32_t blade[kBladeDwords] = {U(p1x), U(p1y), U(z1),   dw, A | 0x1FF800, U(p2x), U(p2y), U(z2),   dw, A | 0x1FFBFF,
                                            U(p2x), U(p2y), U(top2), dw, A | 0x3FF,    U(p1x), U(p1y), U(top1), dw, A};
            out.insert(out.end(), blade, blade + kBladeDwords);
        }
    }
    return true;
}

// the blocks the game makes of a line's blades (header, blades, end; a line with none: an empty block)
template <class Sink>
void Blocks(const std::vector<uint32_t>& blades, Sink&& sink) {
    uint32_t n = uint32_t(blades.size() / kBladeDwords), at = 0;
    do {
        uint32_t cnt = std::min(kBatch, n - at);
        sink(blades.data() + size_t(at) * kBladeDwords, cnt);
        at += cnt;
    } while (at < n);
}

void Expect(const std::vector<uint32_t>& blades) {
    Blocks(blades, [](const uint32_t* b, uint32_t cnt) {
        if (!cnt) {
            g_expect.push_back(0);
            return;
        }
        g_expect.push_back(3 + cnt * kBladeDwords + 2);
        g_expect.push_back(0x417FC);
        g_expect.push_back(8);
        g_expect.push_back(0x40001818 + ((cnt * 5) << 20));
        g_expect.insert(g_expect.end(), b, b + size_t(cnt) * kBladeDwords);
        g_expect.push_back(0x417FC);
        g_expect.push_back(0);
    });
}

// The blades as one draw through DrawVerticesUP (0x42D0C0, stdcall: prim, vertex count, vertices, stride; the SDK
// copies them into its ring at once): quads (8), 4 vertices of 20 bytes a blade, from a buffer of our own in guest
// memory. Pushed as the game does (blocks of 100 in BeginPush / EndPush), every dword went through the SDK's command
// reader: ~1000 blocks or ~300 joined, 5 ms either way for ~55k blades (user's run_perf, 2026-11-27).
constexpr uint32_t kDrawVerticesUP = 0x42D0C0, kQuads = 8, kStride = 20;
uint32_t g_vbuf = 0, g_vcap = 0;  // the vertex buffer, guest memory

void Emit(X86Context& ctx, const uint32_t* blades, uint32_t n) {
    if (!n) return;
    uint32_t bytes = n * kBladeDwords * 4;
    if (bytes > g_vcap) {
        if (g_vbuf) mem::FreeContiguous(g_vbuf);
        g_vcap = (bytes + 0xFFFFF) & ~0xFFFFFu;
        g_vbuf = mem::AllocContiguous(g_vcap, 0, 0xFFFFFFFF, 0x1000);
        if (!g_vbuf) {
            g_vcap = 0;
            LOGR("gr2: grass builder: no %u bytes for the vertices", bytes);
            return;
        }
    }
    std::memcpy(kernel::HostPtr(g_vbuf), blades, bytes);
    X86Context saved = ctx;
    kernel::CallGuest(ctx, kDrawVerticesUP, {kQuads, n * 4, g_vbuf, kStride});
    ctx = saved;
    uint32_t g = g_grass;
    kernel::W32(g + 0x94, std::min(n, kBatch));
    kernel::W32(g + 0x98, 0);
    kernel::W32(g + 0x34, kernel::R32(g + 0x34) + n);
}

// Each type's blades of every line of a pass are gathered and drawn as one at its last line (the type's states and
// texture as the game set them for each line, the same each time: 0x26B800 takes only the type and pass). Up to
// kMerge blades a draw (the SDK's DrawVerticesUP ring takes 2 MB a draw): ~1000 draws a frame became ~7.
// Pass 0 is cut out and writes depth, its order free. Pass 1 (the near grass) blends: the game interleaved the types
// line by line in a walk that turns with the view (0x26D483), so where they overlapped their shading jumped as the
// camera panned (the Xbox too); by type it holds still (user compared with the game's: steadier, and faster; 2026-11-27).
constexpr uint32_t kMerge = 20000;
std::vector<uint32_t> g_acc[3];
bool g_p_last = false;  // the pending line is the pass's last

// a point where the line set up last is due
void Due(X86Context& ctx) {
    if (!g_pending) return;
    g_pending = false;
    bool any = Blades(g_blades);
    uint32_t n = uint32_t(g_blades.size() / kBladeDwords);
    if (any) g_lines++, g_total += n;
    if (g_compare) {
        if (any) Expect(g_blades);
        return;
    }
    if (g_p_type < 3) {  // gathered, drawn at the type's last line
        std::vector<uint32_t>& acc = g_acc[g_p_type];
        acc.insert(acc.end(), g_blades.begin(), g_blades.end());
        // all of it at the last line, in draws of kMerge back to back: cut off mid pass once kMerge were in, a type's
        // first part went before the next type and the rest after, the cut moving with the count, and the near
        // grass's shading jumped (from 5.5x, a type's 20106 near blades; user, F9, 2026-11-27)
        uint32_t have = uint32_t(acc.size() / kBladeDwords);
        if (have && g_p_last) {
            for (uint32_t at = 0; at < have; at += kMerge)
                Emit(ctx, acc.data() + size_t(at) * kBladeDwords, std::min(kMerge, have - at));
            acc.clear();
        }
    } else if (n) {
        Emit(ctx, g_blades.data(), n);
    }
}

// blades still gathered when the pass ends (never, if its last line was seen): drawn now, the last state set
void Leftovers(X86Context& ctx) {
    for (auto& acc : g_acc)
        if (!acc.empty()) {
            static int told = 0;
            if (told++ < 4) LOGR("gr2: grass builder: %zu gathered blades drawn late", acc.size() / kBladeDwords);
            Emit(ctx, acc.data(), uint32_t(acc.size() / kBladeDwords));
            acc.clear();
        }
}

}  // namespace

// grass.cpp's 0x26CE80 hook, before and after the game's builder
void GrassBuilderBegin(X86Context& ctx, uint32_t grass) {
    // the launch setting GR2_GRASS (environment): "game" the game's own builder, "compare" one frame in every 600
    // built both ways and compared in the log; anything else (unset) ours
    static int mode = -1;
    static uint32_t frame = 0;
    if (mode < 0) {
        char v[16] = {};
        GetEnvironmentVariableA("GR2_GRASS", v, sizeof v);
        mode = !_stricmp(v, "game") ? 1 : !_stricmp(v, "compare") ? 2 : 0;
        g_native = mode != 1;
        if (mode) LOGR("gr2: grass builder: %s (GR2_GRASS)", mode == 1 ? "the game's" : "compared every 600 frames");
    }
    if (mode == 2 && frame++ % 600 == 0) g_compare_ask = true;
    g_compare = g_compare_ask;
    g_compare_ask = false;
    g_on = g_native || g_compare;
    if (!g_on) return;
    g_ebp = ctx.esp - 4;  // after its push ebp; mov ebp, esp
    g_grass = grass;
    g_pending = false;
    g_lines = g_total = 0;
    for (auto& acc : g_acc) acc.clear();
    uint32_t cols = kernel::R32(grass + 0x3C), rows = kernel::R32(grass + 0x40), flags = kernel::R32(grass + 0xF4);
    uint32_t points = (cols + 1) * (rows + 1);
    g_marked.assign(points, 0);
    uint32_t* fl = flags ? static_cast<uint32_t*>(kernel::HostPtr(flags)) : nullptr;
    for (uint32_t i = 0; fl && i < points; i++)
        if (fl[i] & 4) {
            g_marked[i] = 1;
            if (!g_compare) fl[i] &= ~4u;  // the game skips the line: its blades are ours
        }
    if (g_compare) {
        g_expect.clear();
        g_actual.clear();
        d3d::CapturePushes(&g_actual);
    }
}

void GrassBuilderEnd(X86Context& ctx) {
    if (!g_on) return;
    if (g_pending) {  // never: the 0x191250 after the loops takes the last line (its frame is gone by now)
        g_pending = false;
        static int told = 0;
        if (told++ < 4) LOGR("gr2: grass builder: a line was left unwritten");
    }
    (void)ctx;
    g_on = false;
    if (!g_compare) {  // the marks back as the cell pass left them
        uint32_t flags = kernel::R32(g_grass + 0xF4);
        uint32_t* fl = flags ? static_cast<uint32_t*>(kernel::HostPtr(flags)) : nullptr;
        for (uint32_t i = 0; fl && i < g_marked.size(); i++)
            if (g_marked[i]) fl[i] |= 4;
        return;
    }
    d3d::CapturePushes(nullptr);
    size_t n = std::min(g_expect.size(), g_actual.size()), diff = n;
    for (size_t i = 0; i < n; i++)
        if (g_expect[i] != g_actual[i]) {
            diff = i;
            break;
        }
    if (diff == n && g_expect.size() == g_actual.size()) {
        LOGR("gr2: grass builder compare: MATCH, %zu dwords, %u lines, %u blades", n, g_lines, g_total);
        return;
    }
    LOGR("gr2: grass builder compare: DIFFER at dword %zu of %zu (game) / %zu (native), %u lines, %u blades", diff,
         g_actual.size(), g_expect.size(), g_lines, g_total);
    for (size_t i = diff > 4 ? diff - 4 : 0; i < diff + 12 && i < n; i++)
        LOGR("gr2:   [%zu] game %08X native %08X%s", i, g_actual[i], g_expect[i], g_actual[i] != g_expect[i] ? "  <" : "");
}

// the points the game's builder would write a line at: the next type's set up (0x26B800, from 0x26D603), the next
// pass's (0x26B730, from 0x26D5C6), and the 0x191250 right after the loops (from 0x26DF93)
X86_EXTERN_FUNC(__imp__sub_0026B800);
X86_FUNC(sub_0026B800) {
    bool ours = g_on && kernel::R32(ctx.esp) == 0x0026D608;
    uint32_t t = kernel::R32(ctx.esp + 4), pass = kernel::R32(ctx.esp + 8);
    if (ours) Due(ctx);
    __imp__sub_0026B800(ctx, base);
    if (ours) {
        g_pending = true;
        g_p_type = t, g_p_pass = pass, g_p_outer = kernel::R32(g_ebp - 0x2C);
        // the pass's last line: the outer one plus its step ([ebp-0x98]) is its end ([ebp-0x68])
        g_p_last = g_p_outer + kernel::R32(g_ebp - 0x98) == kernel::R32(g_ebp - 0x68);
    }
}

X86_EXTERN_FUNC(__imp__sub_0026B730);
X86_FUNC(sub_0026B730) {
    if (g_on && kernel::R32(ctx.esp) == 0x0026D5CB) {
        Due(ctx);
        if (!g_compare) Leftovers(ctx);
    }
    __imp__sub_0026B730(ctx, base);
}

X86_EXTERN_FUNC(__imp__sub_00191250);
X86_FUNC(sub_00191250) {
    if (g_on && kernel::R32(ctx.esp) == 0x0026DF98) {
        Due(ctx);
        if (!g_compare) Leftovers(ctx);
    }
    __imp__sub_00191250(ctx, base);
}

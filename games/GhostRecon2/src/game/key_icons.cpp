// Button icons as the keyboard and mouse's keys while they are in use (as AARoaS). GR2 draws its face buttons (A X B
// Y, Start) from one HUD atlas, 256x256 key 0c7947fb12cc4f4b (texturedumper Key), bottom right, 24 px each. Nothing
// of the game's is shipped: the first time the atlas is seen it is saved from the player's own copy into
// textures\replacement\@kbsrc\ (a group never switched on, texturedumper::AddMaker), and from that two versions are
// drawn at 4x with key caps over the buttons:
//   @kbmenu: the menus' own keys (core/keyboard.cpp's menu layout): A Enter, B Esc, X X, Y Y, Start M
//   @kbplay: play's bindings (game_info.cpp key actions): A Reload, B Inventory, X Vision, Y Command, Start Pause
//            Menu, drawn again whenever a binding changes
// The groups follow the device used last (input::UsingPad) and whether a game menu has the input (menus.cpp).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")

#include <algorithm>
#include <array>
#include <cmath>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "app/app.h"
#include "core/input.h"
#include "core/log.h"
#include "gpu/screen2d.h"
#include "gpu/texturedumper.h"

namespace {

namespace gp = Gdiplus;
namespace fs = std::filesystem;

constexpr uint64_t kAtlas = 0x0c7947fb12cc4f4bull;
constexpr const char* kStem = "256x256_0c7947fb12cc4f4b";
constexpr int kScale = 4;   // drawn at 4x for sharp keys
constexpr int kCell = 24;   // a button's square in the atlas

// the buttons in the atlas (top left of each 24 px square), with play's action for each
struct Button {
    int x, y;
    const char* action;  // play's binding (GameInfo::key_actions name)
    uint16_t menu_key;   // the menus' key, 0: left as the game's
};
constexpr Button kButtons[] = {
    {208, 206, "Reload", VK_RETURN},                 // A
    {232, 206, "Vision", 'X'},                      // X
    {208, 230, "Inventory", VK_ESCAPE},             // B
    {232, 230, "Command / Lock / Range", 'Y'},      // Y
    {232, 182, "Pause Menu", 'M'},                  // Start: the menus' "Menu" prompt (core/keyboard.cpp)
};

const gp::Color kCap(255, 28, 31, 24);      // key face
const gp::Color kEdge(255, 214, 214, 190);  // key rim, text
const gp::Color kLit(255, 150, 196, 84);    // the mouse button meant

uint16_t KeyOf(const char* action) {
    const auto& actions = app::kGame.key_actions;
    const auto& keys = app::Get().keys;
    for (size_t i = 0; i < actions.size() && i < keys.size(); i++)
        if (std::strcmp(actions[i].name, action) == 0) return keys[i][0] ? keys[i][0] : keys[i][1];
    return 0;
}

std::wstring Label(uint16_t key) {
    std::string n = input::KeyName(key);
    auto drop = [&](const char* prefix) {
        if (n.rfind(prefix, 0) == 0) n = n.substr(std::strlen(prefix));
    };
    drop("LEFT ");
    drop("RIGHT ");
    if (n == "MOUSE 4") n = "M4";
    if (n == "MOUSE 5") n = "M5";
    if (n == "BACKSPACE") n = "BKSP";
    if (n == "ESCAPE") n = "ESC";
    if (n == "RETURN") n = "ENTER";
    if (key == VK_UP) return L"\x2191";
    if (key == VK_DOWN) return L"\x2193";
    if (key == VK_LEFT) return L"\x2190";
    if (key == VK_RIGHT) return L"\x2192";
    std::wstring w;
    for (char c : n) w += wchar_t(uint8_t(c));
    return w;
}

void RoundRect(gp::GraphicsPath& p, float x, float y, float w, float h, float r) {
    p.AddArc(x, y, 2 * r, 2 * r, 180, 90);
    p.AddArc(x + w - 2 * r, y, 2 * r, 2 * r, 270, 90);
    p.AddArc(x + w - 2 * r, y + h - 2 * r, 2 * r, 2 * r, 0, 90);
    p.AddArc(x, y + h - 2 * r, 2 * r, 2 * r, 90, 90);
    p.CloseFigure();
}

void Key(gp::Graphics& g, float x, float y, float s, const std::wstring& label) {
    float m = s * 0.06f;
    gp::SolidBrush face(kCap), text(kEdge);
    gp::Pen rim(kEdge, s * 0.06f);
    gp::GraphicsPath cap;
    RoundRect(cap, x + m, y + m, s - 2 * m, s - 2 * m, s * 0.16f);
    g.FillPath(&face, &cap);
    g.DrawPath(&rim, &cap);
    if (label.empty()) return;
    gp::FontFamily family(L"Arial");
    float box = s - 4 * m, size = s * 0.62f;
    gp::StringFormat fmt;
    fmt.SetAlignment(gp::StringAlignmentCenter);
    fmt.SetLineAlignment(gp::StringAlignmentCenter);
    for (; size > 4; size *= 0.9f) {
        gp::Font font(&family, size, gp::FontStyleBold, gp::UnitPixel);
        gp::RectF fit;
        g.MeasureString(label.c_str(), -1, &font, gp::PointF(0, 0), &fmt, &fit);
        if (fit.Width <= box) break;
    }
    gp::Font font(&family, size, gp::FontStyleBold, gp::UnitPixel);
    g.DrawString(label.c_str(), -1, &font, gp::RectF(x, y + s * 0.02f, s, s), &fmt, &text);
}

enum class MouseButton { Left, Right, Middle, Wheel };

void Mouse(gp::Graphics& g, float x, float y, float s, MouseButton button) {
    float w = s * 0.56f, h = s * 0.84f, mx = x + (s - w) / 2, my = y + (s - h) / 2, r = w * 0.45f;
    gp::SolidBrush face(kCap), lit(kLit);
    gp::Pen rim(kEdge, s * 0.06f), thin(kEdge, s * 0.04f);
    gp::GraphicsPath body;
    RoundRect(body, mx, my, w, h, r);
    g.FillPath(&face, &body);
    float split = my + h * 0.42f;
    g.SetClip(&body);
    if (button == MouseButton::Left) g.FillRectangle(&lit, mx, my, w / 2, split - my);
    if (button == MouseButton::Right) g.FillRectangle(&lit, mx + w / 2, my, w / 2, split - my);
    g.ResetClip();
    g.DrawPath(&rim, &body);
    g.DrawLine(&thin, mx, split, mx + w, split);
    g.DrawLine(&thin, mx + w / 2, my, mx + w / 2, split);
    gp::RectF wheel(mx + (w - w * 0.2f) / 2, my + h * 0.12f, w * 0.2f, h * 0.2f);
    bool wheel_lit = button == MouseButton::Middle || button == MouseButton::Wheel;
    g.FillRectangle(wheel_lit ? static_cast<gp::Brush*>(&lit) : &face, wheel);
    g.DrawRectangle(&thin, wheel);
}

void Draw(gp::Graphics& g, float x, float y, float s, uint16_t key) {
    switch (key) {
        case VK_LBUTTON: return Mouse(g, x, y, s, MouseButton::Left);
        case VK_RBUTTON: return Mouse(g, x, y, s, MouseButton::Right);
        case VK_MBUTTON: return Mouse(g, x, y, s, MouseButton::Middle);
        case input::kWheel:
        case input::kWheelUp:
        case input::kWheelDown: return Mouse(g, x, y, s, MouseButton::Wheel);
    }
    Key(g, x, y, s, Label(key));
}

bool PngEncoder(CLSID& out) {
    UINT n = 0, bytes = 0;
    gp::GetImageEncodersSize(&n, &bytes);
    std::vector<uint8_t> buf(bytes);
    auto* codecs = reinterpret_cast<gp::ImageCodecInfo*>(buf.data());
    if (!bytes || gp::GetImageEncoders(n, bytes, codecs) != gp::Ok) return false;
    for (UINT i = 0; i < n; i++)
        if (std::wcscmp(codecs[i].MimeType, L"image/png") == 0) {
            out = codecs[i].Clsid;
            return true;
        }
    return false;
}

fs::path PackDir() { return app::DataDir() / "textures" / "replacement"; }
fs::path Source() { return PackDir() / "@kbsrc" / (std::string(kStem) + "_source.png"); }

// the atlas at 4x with the buttons drawn as keys (keys[i] for kButtons[i], 0 left as the game's) into group
bool Write(const char* group, const std::array<uint16_t, std::size(kButtons)>& keys) {
    static ULONG_PTR token = 0;
    if (!token) {
        gp::GdiplusStartupInput in;
        if (gp::GdiplusStartup(&token, &in, nullptr) != gp::Ok) return false;
    }
    CLSID png;
    if (!PngEncoder(png)) return false;
    gp::Bitmap src(Source().c_str());
    if (src.GetLastStatus() != gp::Ok || src.GetWidth() != 256) return false;
    const int side = 256 * kScale;
    gp::Bitmap bmp(side, side, PixelFormat32bppARGB);
    {
        // The atlas also holds the menus' frame and see-through background panels: the 4x copy must not change them.
        // GDI+'s scaling (border texels faded) and then a hand made bilinear both changed them (brighter panels): an
        // exact copy instead.
        gp::Rect all(0, 0, 256, 256), big(0, 0, side, side);
        gp::BitmapData in{}, out{};
        if (src.LockBits(&all, gp::ImageLockModeRead, PixelFormat32bppARGB, &in) != gp::Ok) return false;
        if (bmp.LockBits(&big, gp::ImageLockModeWrite, PixelFormat32bppARGB, &out) != gp::Ok) {
            src.UnlockBits(&in);
            return false;
        }
        // each texel copied to a 4 x 4 block as it is: a point sampled lookup (the menus' background panels) reads the
        // very colour the game's texture has, which any blending of neighbours changed (brighter panels, striped frame)
        for (int oy = 0; oy < side; oy++) {
            const uint8_t* src_row = static_cast<const uint8_t*>(in.Scan0) + (oy / kScale) * in.Stride;
            uint8_t* row = static_cast<uint8_t*>(out.Scan0) + oy * out.Stride;
            for (int ox = 0; ox < side; ox++) std::memcpy(row + ox * 4, src_row + (ox / kScale) * 4, 4);
        }
        bmp.UnlockBits(&out);
        src.UnlockBits(&in);
        gp::Graphics g(&bmp);
        g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(gp::TextRenderingHintAntiAliasGridFit);
        g.SetCompositingMode(gp::CompositingModeSourceCopy);
        for (size_t i = 0; i < std::size(kButtons); i++) {
            if (!keys[i]) continue;
            const Button& b = kButtons[i];
            gp::SolidBrush clear(gp::Color(0, 0, 0, 0));
            g.FillRectangle(&clear, b.x * kScale, b.y * kScale, kCell * kScale, kCell * kScale);
        }
        g.SetCompositingMode(gp::CompositingModeSourceOver);
        for (size_t i = 0; i < std::size(kButtons); i++) {
            if (!keys[i]) continue;
            const Button& b = kButtons[i];
            Draw(g, float(b.x * kScale), float(b.y * kScale), float(kCell * kScale), keys[i]);
        }
    }
    fs::path dir = PackDir() / (std::string("@") + group);
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::path file = dir / (std::string(kStem) + "_" + group + ".png");
    return bmp.Save(file.c_str(), &png, nullptr) == gp::Ok;
}

// the texture maker: the player's own atlas, as it is, kept to draw from
bool KeepSource(const uint8_t* bgra, uint32_t w, uint32_t h, std::vector<uint8_t>& out, uint32_t& ow, uint32_t& oh) {
    out.assign(bgra, bgra + size_t(w) * h * 4);
    ow = w;
    oh = h;
    return true;
}

// The shoulder buttons' texture (128x128): L (x 0..33, y 0..41) and R (y 43..84) top left, the name wheel's ring
// (name_entry.cpp) right of them. Server Settings' page tabs show L and R big at the top (user screenshot,
// 2026-12-04); the menus' Q and E are those shoulders (core/keyboard.cpp). @kbmenu gets it at 4x with Q and E keys
// over them, the ring as it is.
constexpr uint64_t kShoulders = 0xc6fc01ec2e46e986ull;
constexpr const char* kShoulderStem = "128x128_c6fc01ec2e46e986";
fs::path ShoulderSource() { return PackDir() / "@kbsrc" / (std::string(kShoulderStem) + "_source.png"); }

void KeyBox(gp::Graphics& g, float x, float y, float w, float h, const wchar_t* label) {
    float m = w * 0.06f;
    gp::SolidBrush face(kCap), text(kEdge);
    gp::Pen rim(kEdge, w * 0.06f);
    gp::GraphicsPath cap;
    RoundRect(cap, x + m, y + m, w - 2 * m, h - 2 * m, w * 0.16f);
    g.FillPath(&face, &cap);
    g.DrawPath(&rim, &cap);
    gp::FontFamily family(L"Arial");
    gp::Font font(&family, w * 0.62f, gp::FontStyleBold, gp::UnitPixel);
    gp::StringFormat fmt;
    fmt.SetAlignment(gp::StringAlignmentCenter);
    fmt.SetLineAlignment(gp::StringAlignmentCenter);
    g.DrawString(label, -1, &font, gp::RectF(x, y + h * 0.02f, w, h), &fmt, &text);
}

bool WriteShoulders() {
    static ULONG_PTR token = 0;
    if (!token) {
        gp::GdiplusStartupInput in;
        if (gp::GdiplusStartup(&token, &in, nullptr) != gp::Ok) return false;
    }
    CLSID png;
    if (!PngEncoder(png)) return false;
    gp::Bitmap src(ShoulderSource().c_str());
    if (src.GetLastStatus() != gp::Ok || src.GetWidth() != 128 || src.GetHeight() != 128) return false;
    const int side = 128 * kScale;
    gp::Bitmap bmp(side, side, PixelFormat32bppARGB);
    {
        gp::Rect all(0, 0, 128, 128), big(0, 0, side, side);
        gp::BitmapData in{}, out{};
        if (src.LockBits(&all, gp::ImageLockModeRead, PixelFormat32bppARGB, &in) != gp::Ok) return false;
        if (bmp.LockBits(&big, gp::ImageLockModeWrite, PixelFormat32bppARGB, &out) != gp::Ok) {
            src.UnlockBits(&in);
            return false;
        }
        for (int oy = 0; oy < side; oy++) {  // an exact copy at 4x, as the atlas's
            const uint8_t* src_row = static_cast<const uint8_t*>(in.Scan0) + (oy / kScale) * in.Stride;
            uint8_t* row = static_cast<uint8_t*>(out.Scan0) + oy * out.Stride;
            for (int ox = 0; ox < side; ox++) std::memcpy(row + ox * 4, src_row + (ox / kScale) * 4, 4);
        }
        bmp.UnlockBits(&out);
        src.UnlockBits(&in);
        gp::Graphics g(&bmp);
        g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(gp::TextRenderingHintAntiAliasGridFit);
        g.SetCompositingMode(gp::CompositingModeSourceCopy);
        gp::SolidBrush clear(gp::Color(0, 0, 0, 0));
        g.FillRectangle(&clear, 0, 0, 34 * kScale, 42 * kScale);
        g.FillRectangle(&clear, 0, 43 * kScale, 34 * kScale, 42 * kScale);
        g.SetCompositingMode(gp::CompositingModeSourceOver);
        KeyBox(g, 0, 0, 34.0f * kScale, 42.0f * kScale, L"Q");
        KeyBox(g, 0, 43.0f * kScale, 34.0f * kScale, 42.0f * kScale, L"E");
    }
    fs::path dir = PackDir() / "@kbmenu";
    std::error_code ec;
    fs::create_directories(dir, ec);
    return bmp.Save((dir / (std::string(kShoulderStem) + "_kbmenu.png")).c_str(), &png, nullptr) == gp::Ok;
}

std::array<uint16_t, std::size(kButtons)> g_drawn_play{};
bool g_drawn_menu = false;
std::atomic<bool> g_busy{false};

// Split screen: the keyboard's sheet only on the keyboard player's prompts, the game's own buttons on the others'
// (user screenshots, 2026-12-02: player two's "Press A to join" and weapon prompts showed keys). A prompt's player is
// told by its place on the 4:3 canvas (clip space, y up):
//   in play, by the player views the game set up last frame: two, the top half player 1 and the bottom player 2;
//   three or four, the quarters (top left 1, top right 2, bottom left 3, bottom right 4)
//   in the front end (no player view), once a player besides the keyboard's has a controller plugged in: Profile
//   Selection's four panels (the grid's middle at x 0, y -0.04; it reaches y 0.62 .. -0.7), the prompts below them
//   (Menu, Back, Accept) player 1's
//   ... and a 3D frame with no player view set up (the loadout at a mission's start comes before them: its prompts went
//   by the front end's panels, player one's Accept taken for player two's; user, 2026-12-02): the players with a
//   device connected stand for the views
std::atomic<int> g_views{0};        // player views set up last frame (widescreen.cpp's count)
std::atomic<bool> g_split{false};   // another player has a controller plugged in
std::atomic<int> g_connected{1};    // players with a device connected (the keyboard, or a plugged controller)
// the pause menu (a menu over the play views) fills the screen for the player who pressed Start: in split screen its
// lower half went to player 2 (user screenshot, 2026-12-02)
std::atomic<int> g_pauser{0};        // the port that pressed Start last
std::atomic<bool> g_paused{false};   // a menu has the input over the play views

// the player views' viewports (widescreen.cpp PlayerViews), copied each frame for the render thread
std::mutex g_vp_lock;
uint32_t g_vp[4][4] = {};
int g_vp_n = 0;

int PlayerAt(const float box[4]) {
    float cx = (box[0] + box[2]) * 0.5f, cy = (box[1] + box[3]) * 0.5f;
    int views = g_views;
    if (g_paused) return g_pauser;
    if (views >= 2) {  // the view whose viewport holds the prompt's middle (in the game's 640 x 480)
        float gx = (cx + 1) * 320, gy = (1 - cy) * 240;
        std::lock_guard l(g_vp_lock);
        for (int i = 0; i < g_vp_n; i++)
            if (gx >= g_vp[i][0] && gx < g_vp[i][0] + g_vp[i][2] && gy >= g_vp[i][1] && gy < g_vp[i][1] + g_vp[i][3]) return i;
        return 0;
    }
    if (views == 0 && gpu::screen2d::Frame3D()) views = g_connected;
    if (views >= 3) return (cy < 0 ? 2 : 0) + (cx > 0 ? 1 : 0);
    if (views == 2) return cy < 0 ? 1 : 0;
    if (views == 1 || !g_split) return 0;
    if (cy > 0.62f || cy < -0.7f) return 0;  // the front end's prompts below the panels (and titles above)
    // the middle column: a dialog over the screen, not a panel's (the After Action Review's high score box: icons at
    // x -0.14 .. -0.01 went to player 3 with a controller on player 2; user screenshots, Summit Strike 2026-12-02)
    if (std::fabs(cx) < 0.2f) return 0;
    // Profile Selection's quarters only while icons show in two quarters or more: its panels each have prompts, a
    // dialog's are in one place (Leave Mission's A at x -0.34 .. -0.27, y -0.18 .. -0.08 went to player 3 and kept
    // the pad's A; Summit Strike's log, 2026-12-02, the same engine)
    int q = (cy < -0.04f ? 2 : 0) + (cx > 0 ? 1 : 0);
    static std::atomic<uint64_t> seen[4] = {};
    uint64_t now = GetTickCount64();
    seen[q] = now;
    int quarters = 0;
    for (auto& s : seen) quarters += now - s.load() < 300;
    // ... and kept while panel icons go on showing with no gap: a player who joined shows their profile, no icon, and
    // the one quarter left with "Press A to join" went to player 1 (the keyboard's Enter; user screenshots, 2026-12-04)
    static std::atomic<uint64_t> last{0};
    static std::atomic<bool> per_panel{false};
    bool going = now - last.exchange(now) < 500;
    if (quarters >= 2) per_panel = true;
    else if (!going) per_panel = false;
    bool panels = per_panel.load();
    static std::atomic<int> was{-1};
    if (was.exchange(panels) != int(panels))
        LOGR("key icons: front end split, icons in %d quarters: %s", quarters, panels ? "per panel" : "player 1's");
    return panels ? q : 0;
}

// A player's own part of the screen in split screen (the loadout, menu_mouse.cpp): the game draws their 2D there at
// half size, a full screen menu's layout. ccx, ccy: its middle on the 4:3 canvas (clip space, y up); rx: how far it
// reaches across from there (the canvas's whole width for a half, a quarter's half); wx: its middle on the window
// (window heights from the window's middle), wy: its top (window heights). The runtime places a view's 2D by the
// view's own viewport (screen2d.cpp Place: centred pieces about the viewport's middle), so a quarter's menu sits in
// the middle of its quarter of the wide frame, not where the 4:3 canvas has it. From the player's viewport.
std::atomic<float> g_panel_cx[app::kPlayers] = {};  // each player's loadout panel's middle across (canvas clip)
bool PlayerFrame(int p, float f[5]) {
    if (g_views < 2 || p < 0) return false;
    std::lock_guard l(g_vp_lock);
    if (p >= g_vp_n) return false;
    const uint32_t* v = g_vp[p];
    float mx = (float(v[0]) + float(v[2]) * 0.5f) / 320 - 1, my = 1 - (float(v[1]) + float(v[3]) * 0.5f) / 240;
    float frame = app::Widescreen() ? app::WideAspect() : 4.0f / 3.0f;
    // the menu's middle across: its panel's, once seen. A quarter's is not the viewport's: the game draws it toward the
    // screen's middle (x -0.44 / 0.43 on the canvas, the quarters' middles -0.5 / 0.5; 3-player log, 2026-12-02)
    float cx = g_panel_cx[p].load();
    if (!(std::fabs(cx - mx) < 0.2f)) cx = mx;  // none seen yet (or another layout's)
    // on the window: the runtime narrows the view's 2D about its viewport's middle (screen2d.cpp Place), then the
    // canvas spreads over the wide frame
    float placed = mx + (cx - mx) * app::Narrow();
    f[0] = cx, f[1] = my, f[2] = float(v[2]) / 640, f[3] = placed * frame / 2, f[4] = float(v[1]) / 480;
    return true;
}

// split screen's loadout (KeyboardLoadout): when each player's part last showed its panel, and small prompts on its
// prompt bar
std::atomic<uint64_t> g_panel_at[app::kPlayers] = {}, g_bar_at[app::kPlayers] = {};
void NoteLoadout(const float box[4], int player) {
    float f[5];
    if (g_paused || !PlayerFrame(player, f)) return;
    float w = box[2] - box[0], h = box[3] - box[1], cx = (box[0] + box[2]) * 0.5f, cy = (box[1] + box[3]) * 0.5f;
    uint64_t now = GetTickCount64();
    // the panel: 0.86 x 0.85 of the canvas in a half (log); a quarter's the same (half size both ways), by its middle
    if (w > 0.8f && w < 0.92f && h > 0.78f && h < 0.92f && std::fabs(cx - f[0]) < 0.15f) {
        g_panel_at[player] = now;
        g_panel_cx[player] = cx;
    }
    // in the part's own window heights (x from its middle, y from its top), as a full screen menu's
    float x = (cx - f[0]) * 2 / 3 * 2, y = ((1 - cy) / 2 - f[4]) * 2;
    if (w < 0.15f && h < 0.15f && std::fabs(x) < 0.6f && y > 0.8f && y < 1.0f) g_bar_at[player] = now;
}

}  // namespace

extern uint32_t g_view_setups;  // widescreen.cpp: the player view camera set ups so far
int PlayerViews(uint32_t out[4][4]);  // widescreen.cpp: the player views' viewports, player 1 first

// GameInfo::texture_swap (render thread): the keyboard's sheet only where the prompt is the keyboard player's
bool KeyIconSwap(uint64_t key, const float box[4], bool boxed) {
    if (key != kAtlas || !boxed) return true;
    int player = PlayerAt(box);
    bool keys = player >= 0 && player < app::kPlayers && app::Get().players[size_t(player)].keyboard;
    static std::atomic<int> told{0};  // which atlas draws went to a player without the keyboard (first ones)
    if (!keys && told < 24) {
        told++;
        LOGR("key icons: atlas draw at (%.3f..%.3f, %.3f..%.3f) given to player %d, not the keyboard's (views %d, split %d, "
             "paused %d, pauser %d)", box[0], box[2], box[1], box[3], player + 1, g_views.load(), int(g_split.load()),
             int(g_paused.load()), g_pauser.load());
    }
    NoteLoadout(box, player);
    // a panel drawn from the atlas (split screen's loadout, 0.86 x 0.85 of the canvas): the game's own sheet. The
    // keyboard sheet's pixels under it differ, a see-through strip down its right side (user screenshot, 2026-12-02);
    // the keys are icons, all far smaller
    if (box[2] - box[0] > 0.5f || box[3] - box[1] > 0.5f) return false;
    return keys;
}

// Split screen's loadout (co-op: the game does not pause for it, so it counted as play: the keys in their play layout,
// the mouse looking; user, 2026-12-02). Each player's loadout is drawn in their part of the screen (a half, or a
// quarter with 3-4 players), the single player screens at half size: its panel (an atlas piece 0.86 x 0.85 of the
// canvas, centred across its part; log) opens it, and it stays while small prompts are on its part's prompt bar (the
// edit screens). menus.cpp gives the keyboard's player the menu input then, menu_mouse.cpp maps the cursor and the
// icons into the part (frame: PlayerFrame's).
bool KeyboardLoadout(float frame[5]) {
    static bool on = false;
    int p = input::KeyboardPort();
    uint64_t now = GetTickCount64();
    bool split = !g_paused && PlayerFrame(p, frame);
    bool panel = split && now - g_panel_at[p] < 300, bar = split && now - g_bar_at[p] < 300;
    bool was = on;
    on = panel || (on && bar);
    if (on != was)
        LOGR("gr2: split screen: player %d's loadout %s (%d views; part at %.2f %.2f)", p + 1,
             on ? "open: menu input" : "closed", int(g_views), frame[3], frame[4]);
    return on;
}

// each frame (hooks.cpp): the icons kept current, the groups following the device and the menus
// each port's input as given to the game (movement.cpp): Start's press names the pause menu's player
void KeyIconsPad(int port, const input::Pad& pad) {
    static bool held[app::kPlayers] = {};
    if (port < 0 || port >= app::kPlayers) return;
    bool start = (pad.buttons & 0x10) != 0;
    if (start && !held[port]) g_pauser = port;
    held[port] = start;
}

void KeyIconsFrame(bool menu, bool paused) {
    g_paused = paused;
    static bool added = false;
    if (!added) {
        added = true;
        std::string file = std::string("@kbsrc/") + kStem + "_source.png";
        static std::string keep = file;  // AddMaker keeps the pointer
        gpu::texturedumper::AddMaker(kAtlas, keep.c_str(), KeepSource);
        static std::string keep_shoulders = std::string("@kbsrc/") + kShoulderStem + "_source.png";
        gpu::texturedumper::AddMaker(kShoulders, keep_shoulders.c_str(), KeepSource);
    }
    {  // split screen (KeyIconSwap): the player views set up since the last frame, and another player's controller
        static uint32_t setups_was = 0;
        uint32_t setups = g_view_setups;
        int counted = int(setups - setups_was);
        setups_was = setups;
        bool split = false;
        int keys = input::KeyboardPort(), connected = 0;
        for (int p = 0; p < app::kPlayers; p++) {
            const app::PlayerDevices& d = app::Get().players[size_t(p)];
            bool plugged = d.pad >= 0 && input::SlotPlugged(d.pad);
            if (p != keys && plugged) split = true;
            if (d.keyboard || plugged) connected++;
        }
        g_split = split;
        g_connected = std::max(connected, 1);
        // the views by the viewports the game set for them (widescreen.cpp PlayerViews), not by count or shape: a
        // 2-player game sets up 4 views a frame, and 3 players are two quarters over a half (log 2026-12-02)
        uint32_t vp[4][4];
        int n = counted == 0 ? 0 : PlayerViews(vp);
        {
            std::lock_guard l(g_vp_lock);
            std::memcpy(g_vp, vp, sizeof vp);
            g_vp_n = n;
        }
        g_views = counted == 0 ? 0 : n >= 2 ? n : 1;
        static int told_views = -1;
        if (g_views != told_views && g_views >= 2) {
            std::string s;
            for (int i = 0; i < n; i++) {
                char t[48];
                std::snprintf(t, sizeof t, " %u,%u %ux%u", vp[i][0], vp[i][1], vp[i][2], vp[i][3]);
                s += t;
            }
            LOGR("gr2: split screen: %d player views:%s", int(g_views), s.c_str());
        }
        told_views = g_views;
    }
    bool keyboard = !input::UsingPad();
    gpu::texturedumper::SetPackGroup("kbmenu", keyboard && menu);
    gpu::texturedumper::SetPackGroup("kbplay", keyboard && !menu);
    static int tick = 0;
    if (g_busy || ++tick % 30) return;  // twice a second
    std::error_code ec;
    static bool shoulders_drawn = false;  // the shoulders' keys: once, after their source is kept
    if (!shoulders_drawn && fs::exists(ShoulderSource(), ec)) {
        shoulders_drawn = true;
        g_busy = true;
        std::thread([] {
            LOGR("key icons: shoulders (Q / E) %s", WriteShoulders() ? "drawn" : "not drawn");
            g_busy = false;
        }).detach();
        return;
    }
    if (!fs::exists(Source(), ec)) return;
    std::array<uint16_t, std::size(kButtons)> play{}, menu_keys{};
    for (size_t i = 0; i < std::size(kButtons); i++) {
        play[i] = KeyOf(kButtons[i].action);
        menu_keys[i] = kButtons[i].menu_key;
    }
    if (play == g_drawn_play && g_drawn_menu) return;
    bool do_menu = !g_drawn_menu;
    g_drawn_play = play;
    g_drawn_menu = true;
    g_busy = true;
    std::thread([play, menu_keys, do_menu] {
        bool ok = Write("kbplay", play);
        if (do_menu) ok = Write("kbmenu", menu_keys) && ok;
        LOGR("key icons: %s", ok ? "drawn" : "not drawn");
        g_busy = false;
    }).detach();
}

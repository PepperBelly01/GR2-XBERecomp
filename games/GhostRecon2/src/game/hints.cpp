// The hints and training texts that name the controller's buttons (shell\strings_x.res, UTF-16: "Hint: To reload
// your weapon tap the A button.") name the keyboard and mouse's keys while they are in use, and the controller's
// again with a controller (input::UsingPad). The keys are the player's own bindings (Settings::keys), so a rebound key
// is named. The game keeps its strings in memory once loaded: each copy is found by a search of the game's memory
// (at the start, a few times) and rewritten in place whenever the device or a binding changes. A text drawn as it
// was laid out (on screen already) changes the next time it is shown. Ghost Recon 2 has the same file (gamesGhostRecon2srcgamehints.cpp, kept the same). The keyboard's text is never longer than the
// game's own (it is written in its place; what is left is zeros): one that would be is left as the game's and logged.
#include <array>
#include <chrono>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

#include "app/app.h"
#include "core/input.h"
#include "core/log.h"
#include "kernel/memory.h"

namespace {

// the game's text, and the keyboard's: {Name} is the key bound to that action (GameInfo::key_actions), {Move} the
// four movement keys. Ghost Recon 2 has some of these, Summit Strike all; a text not found is skipped
struct Hint {
    const char16_t* pad;
    const char* keys;
};
const Hint kHints[] = {
    {u"Hint: To reload your weapon tap the A button.", "Hint: To reload your weapon tap {Reload}."},
    {u"Hint: To peek around an obstacle press Left or Right on the D-pad.",
     "Hint: To peek around an obstacle press {Peek Left} or {Peek Right}."},
    {u"Hint: To Change your stance press Up or Down on the D-pad.",
     "Hint: To change your stance press {Stance Up} or {Stance Down}."},
    {u"Hint: To view the Reference Map pull and hold the Left Trigger.  To navigate the map use the Left thumbstick.",
     "Hint: To view the Reference Map hold {Reference Map}.  To navigate the map use {Move}."},
    {u"Hint: To view the Reference Map press and hold the Left Trigger.  To navigate the map use the Left thumbstick.",
     "Hint: To view the Reference Map hold {Reference Map}.  To navigate the map use {Move}."},
    {u"Hint: To man a fixed weapon click the Left thumbstick when the Man a Fixed Gun icon appears on the HUD.",
     "Hint: To man a fixed weapon press {Action} when the Man a Fixed Gun icon appears on the HUD."},
    {u"Hint: To order your team to destroy a vehicle position the reticule over the target vehicle and press the Y "
     u"button.",
     "Hint: To order your team to destroy a vehicle position the reticule over the target vehicle and press "
     "{Command / Lock / Range}."},
    {u"Hint: To refill your ammo and equipment move to a supply point and Click the Left thumbstick when the Refill "
     u"Ammo icon appears on the HUD.",
     "Hint: To refill your ammo and equipment move to a supply point and press {Action} when the Refill Ammo icon "
     "appears on the HUD."},
    {u"Hint: Press and hold the Y button to bring up the Squad Orders Menu.",
     "Hint: Press and hold {Command / Lock / Range} to bring up the Squad Orders Menu."},
    {u"Hint: To swap weapons stand over a weapon and Click the Left thumbstick when the Swap Weapons icon appears on "
     u"the HUD.",
     "Hint: To swap weapons stand over a weapon and press {Action} when the Swap Weapons icon appears on the HUD."},
    {u"Hint: To call in an artillery strike position the reticule over a target and press and hold the White button "
     u"for one second.",
     "Hint: To call in an artillery strike position the reticule over a target and hold {Toggle Fire / Designate "
     "Target} for one second."},
    {u"Hint: To activate the gun camera press the Black button.  To aim the gun camera around obstacles use the Left "
     u"thumbstick.",
     "Hint: To activate the gun camera press {Team Regroup / Gun Camera}.  To aim the gun camera around obstacles use "
     "{Move}."},
    {u"Hint: To set the range for airburst grenades place the reticule over the desired distance and tap the Y button.",
     "Hint: To set the range for airburst grenades place the reticule over the desired distance and tap {Command / "
     "Lock / Range}."},
    // training
    {u"To climb over low-lying objects click the Left thumbstick when the clamber icon appears on your HUD.",
     "To climb over low-lying objects press {Action} when the clamber icon appears on your HUD."},
    {u"To Change your stance press Up or Down on the D-pad.", "To change your stance press {Stance Up} or {Stance Down}."},
    {u"To peek around an obstacle press Left or Right on the D-pad.",
     "To peek around an obstacle press {Peek Left} or {Peek Right}."},
    {u"To swap weapons stand next to the tables and Click the Left thumbstick when the icon appears on the HUD.",
     "To swap weapons stand next to the tables and press {Action} when the icon appears on the HUD."},
    {u"To man a fixed weapon click the Left thumbstick when the Man a Fixed Gun icon appears on the HUD.",
     "To man a fixed weapon press {Action} when the Man a Fixed Gun icon appears on the HUD."},
    {u"To refill your ammo and equipment move to a supply point and Click the Left thumbstick when the Refill Ammo icon "
     u"appears on the HUD.  Supply points will appear as purple squares on the reference map.",
     "To refill your ammo and equipment move to a supply point and press {Action} when the Refill Ammo icon appears on "
     "the HUD.  Supply points will appear as purple squares on the reference map."},
    {u"The OICW gun camera allows the user to peek and fire around a corner without exposing themselves.  To switch to "
     u"gun camera mode, get behind cover and press the Black button.  Use the left thumbstick to control your view.",
     "The OICW gun camera allows the user to peek and fire around a corner without exposing themselves.  To switch to "
     "gun camera mode, get behind cover and press {Team Regroup / Gun Camera}.  Use {Move} to control your view."},
    {u"To call an airstrike press and hold the White button.  Air support will notify you when they are on the way.",
     "To call an airstrike press and hold {Toggle Fire / Designate Target}.  Air support will notify you when they are "
     "on the way."},
    {u"To place an equipped claymore pull the right trigger to set the mine.  Face it towards your target.",
     "To place an equipped claymore press {Fire} to set the mine.  Face it towards your target."},
    {u"When the claymore is set move to a safe distance and pull the right trigger to detonate it.",
     "When the claymore is set move to a safe distance and press {Fire} to detonate it."},
    {u"To throw and detonate an equipped satchel charge pull the right trigger when facing your target.  The charge "
     u"will explode automatically. ",
     "To throw and detonate an equipped satchel charge press {Fire} when facing your target.  The charge will explode "
     "automatically. "},
    {u"To throw an equipped grenade a short distance quickly tap the right trigger.",
     "To throw an equipped grenade a short distance quickly tap {Fire}."},
    {u"To throw an equipped grenade for a long distance hold down the right trigger for a few seconds and then release.",
     "To throw an equipped grenade for a long distance hold down {Fire} for a few seconds and then release."},
    {u"Aim the reticule over the target and hold the right trigger down.  Hold the trigger down for seven seconds with "
     u"the reticule on the target and it will be designated for an air strike.",
     "Aim the reticule over the target and hold {Fire} down.  Hold it down for seven seconds with the reticule on the "
     "target and it will be designated for an air strike."},
    {u"To equip a Laser Designator press and hold the B button and select it from the menu.",
     "To equip a Laser Designator press and hold {Inventory} and select it from the menu."},
    {u"To place an equipped Demo Charge move into the target area and pull the right trigger.  ",
     "To place an equipped Demo Charge move into the target area and press {Fire}.  "},
    // the order menus: held from the keyboard, the mouse points them (GameInfo::radial_menu_dpad)
    {u"To bring up the Team Orders Menu press and hold the Y button.  The Team Orders Menu contains the Suppress, "
     u"Flanking, and Hold commands.  Press the D-pad in a direction to select an order.",
     "To bring up the Team Orders Menu press and hold {Command / Lock / Range}.  The Team Orders Menu contains the "
     "Suppress, Flanking, and Hold commands.  Move the mouse in a direction to select an order."},
    {u"To order your teammates to flank press and hold the Y button and press either Left or Right on the D-pad.",
     "To order your teammates to flank press and hold {Command / Lock / Range} and move the mouse left or right."},
    {u"To order your teammates to hold position press and hold the Y button and press down on the D-pad.",
     "To order your teammates to hold position press and hold {Command / Lock / Range} and move the mouse down."},
    {u"To order your teammates to regroup, tap the Black button.",
     "To order your teammates to regroup, tap {Team Regroup / Gun Camera}."},
    {u"Order your team to suppress a target by placing your reticule over the target area, then pressing and holding "
     u"the Y button and pushing Up on the D-pad.",
     "Order your team to suppress a target by placing your reticule over the target area, then holding {Command / "
     "Lock / Range} and moving the mouse up."},
    {u"To order your teammates to hold fire, tap the White button.   ",
     "To order your teammates to hold fire, tap {Toggle Fire / Designate Target}.   "},
    {u"To order you team to advance tap the Y button.", "To order your team to advance tap {Command / Lock / Range}."},
    {u"Order your teammates to man an emplaced weapon by tapping the Y button when the Use Emplaced Weapon text appears "
     u"in the HUD.",
     "Order your teammates to man an emplaced weapon by tapping {Command / Lock / Range} when the Use Emplaced Weapon "
     "text appears in the HUD."},
    {u"Order your teammates to place a demo charge in the target area by tapping the Y button when the Demo icon "
     u"appears in the HUD.",
     "Order your teammates to place a demo charge in the target area by tapping {Command / Lock / Range} when the "
     "Demo icon appears in the HUD."},
    {u"To order your teammates to medic an incapacitated soldier place the reticule over the injured Ghost and tap the "
     u"Y button when the Medic Icon appears.",
     "To order your teammates to medic an incapacitated soldier place the reticule over the injured Ghost and tap "
     "{Command / Lock / Range} when the Medic Icon appears."},
    {u"To bring up the rate of fire menu, hold down the A button.  Press the D-pad in a direction to select a rate of "
     u"fire.",
     "To bring up the rate of fire menu, hold down {Reload}.  Move the mouse in a direction to select a rate of fire."},
    // Ghost Recon 2's own wordings
    {u"Tip: To toggle Night Vision on/off tap the X button.", "Tip: To toggle Night Vision on/off tap {Vision}."},
    {u"Hint: To call in an air strike position the reticule over a target and press the White button.",
     "Hint: To call in an air strike position the reticule over a target and press {Toggle Fire / Designate "
     "Target}."},
    {u"Hint: To set the range for airburst grenades tap the Y button.",
     "Hint: To set the range for airburst grenades tap {Command / Lock / Range}."},
    {u"Hint: To activate the gun camera press the Black button.  To aim the gun camera use the Left thumbstick or the "
     u"D-pad.",
     "Hint: To activate the gun camera press {Team Regroup / Gun Camera}.  To aim the gun camera use {Move}."},
    {u"When the claymore is set move to a safe distance and press the right trigger to detonate it.",
     "When the claymore is set move to a safe distance and press {Fire} to detonate it."},
    {u"To place and detonate an equipped claymore press the right trigger to set the mine.  Face it towards your "
     u"target.",
     "To place and detonate an equipped claymore press {Fire} to set the mine.  Face it towards your target."},
    {u"To throw and detonate an equipped satchel charge press the right trigger when facing your target.  The charge "
     u"will explode automatically. ",
     "To throw and detonate an equipped satchel charge press {Fire} when facing your target.  The charge will explode "
     "automatically. "},
    {u"To place an equipped Demo Charge move into the target area and press the right trigger.  ",
     "To place an equipped Demo Charge move into the target area and press {Fire}.  "},
    {u"Order your team to suppress a target by placing your reticule over the target area, then press and hold the Y "
     u"button and push Up on the D-pad.",
     "Order your team to suppress a target by placing your reticule over the target area, then hold {Command / Lock / "
     "Range} and move the mouse up."},
    {u"To swap weapons stand over a weapon and Click the Left thumbstick when the Swap Weapons icon appears on the HUD.",
     "To swap weapons stand over a weapon and press {Action} when the Swap Weapons icon appears on the HUD."},
    // menus and play
    {u"Use the left thumbstick or D-pad to edit your equipment.", "Click a slot or use the arrow keys to edit."},
    {u"Right Trigger to Respawn", "{Fire} to Respawn"},
    {u"BACK to Close", "{Scoreboard} to Close"},
};
constexpr size_t kCount = std::size(kHints);

struct Copy {
    uint32_t va;  // where the text is
    int hint;     // kHints
    std::u16string shown;  // what was last written there (the game's own until then)
};
std::vector<Copy> g_copies;
std::vector<std::u16string> g_pad;  // kHints[].pad, sized
bool g_found_any = false;  // a search found the texts

// "LEFT MOUSE" -> "Left Mouse"
std::string Title(std::string s) {
    bool start = true;
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z' && !start) c = char(c - 'A' + 'a');
        start = c == ' ';
    }
    return s;
}

std::string KeyOf(const char* action) {
    const auto& acts = app::kGame.key_actions;
    const auto& keys = app::Get().keys;
    for (size_t i = 0; i < acts.size() && i < keys.size(); i++)
        if (std::strcmp(acts[i].name, action) == 0) return Title(input::KeyName(keys[i][0] ? keys[i][0] : keys[i][1]));
    return "";
}

// the keyboard's text, or the game's when a key is not bound or it would be longer
std::u16string KeysText(int h) {
    std::string out;
    for (const char* p = kHints[h].keys; *p;) {
        if (*p != '{') {
            out += *p++;
            continue;
        }
        const char* end = std::strchr(p, '}');
        std::string name(p + 1, end);
        p = end + 1;
        std::string key;
        if (name == "Move") {
            std::string f = KeyOf("Move Forward"), l = KeyOf("Move Left"), b = KeyOf("Move Back"), r = KeyOf("Move Right");
            key = f.size() == 1 && l.size() == 1 && b.size() == 1 && r.size() == 1 ? f + l + b + r : "the movement keys";
        } else {
            key = KeyOf(name.c_str());
        }
        if (key.empty()) return g_pad[h];
        out += key;
    }
    std::u16string t(out.begin(), out.end());
    if (t.size() > g_pad[h].size()) {
        static std::vector<bool> said(kCount);
        if (!said[h]) LOGR("gr2: hints: the keyboard's text is longer than the game's, kept: %s", out.c_str());
        said[h] = true;
        return g_pad[h];
    }
    return t;
}

// every copy of each text in the game's memory (2 byte aligned)
void Search() {
    auto t0 = std::chrono::steady_clock::now();
    struct Range {
        uint32_t lo, hi;
    };
    const Range ranges[] = {{mem::kUserLow, 0x08000000}, {mem::kContiguousBase, mem::kContiguousBase + mem::kPhysicalSize}};
    std::vector<Copy> found;
    std::vector<int> per(kCount);
    for (const Range& r : ranges)
        for (uint32_t va = r.lo; va < r.hi; va += mem::kPage) {
            if (!mem::IsCommitted(va)) continue;
            const uint8_t* page = mem::Base() + va;
            for (uint32_t o = 0; o + 2 <= mem::kPage; o += 2) {
                if (page[o + 1] != 0) continue;
                uint8_t c = page[o];
                if (c != 'H' && c != 'T' && c != 'O' && c != 'A' && c != 'W' && c != 'U' && c != 'R' && c != 'B') continue;
                for (size_t h = 0; h < kCount; h++) {
                    const std::u16string& t = g_pad[h];
                    if (t[0] != c || va + o + t.size() * 2 > r.hi) continue;
                    // a text may run onto the next page: both committed
                    if (o + t.size() * 2 > mem::kPage && !mem::IsCommitted(va + mem::kPage)) continue;
                    if (std::memcmp(page + o, t.data(), t.size() * 2) != 0) continue;
                    found.push_back({va + o, int(h), t});
                    per[h]++;
                }
            }
        }
    int texts = 0;
    for (int n : per) texts += n > 0;
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    LOGR("gr2: hints: %zu copies of %d of %zu texts found (%.0f ms)", found.size(), texts, kCount, ms);
    // copies already rewritten stay known (the search looks for the game's text only)
    for (const Copy& c : g_copies) {
        bool have = false;
        for (const Copy& f : found) have |= f.va == c.va;
        if (!have) found.push_back(c);
    }
    g_copies = std::move(found);
    g_found_any = !g_copies.empty();
}

}  // namespace

// each frame (hooks.cpp)
void HintsFrame() {
    if (g_pad.empty())
        for (const Hint& h : kHints) g_pad.emplace_back(h.pad);
    // searched as the game starts until found (the strings load with the front end: all at 4 s, log 2026-12-03), and
    // not again (each search is a 40 ms frame)
    static int frames = 0;
    static int searches = 0;
    frames++;
    bool search = !g_found_any && searches < 30 && frames % 120 == 60;
    if (search) Search(), searches++;
    // the keyboard's texts: the bindings, read again whenever they change
    static std::vector<std::array<uint16_t, 2>> keys_were;
    static std::vector<std::u16string> keys_text;
    bool keys_changed = app::Get().keys != keys_were;
    if (keys_changed) {
        keys_were = app::Get().keys;
        keys_text.clear();
        for (size_t h = 0; h < kCount; h++) keys_text.push_back(KeysText(int(h)));
    }
    static int shown = -1;  // 0 the controller's, 1 the keyboard's
    int want = input::UsingPad() ? 0 : 1;
    if (want == shown && !keys_changed && !search) return;
    if (want != shown) LOGR("gr2: hints: the %s's texts", want ? "keyboard" : "controller");
    shown = want;
    for (Copy& c : g_copies) {
        const std::u16string& to = want ? keys_text[c.hint] : g_pad[c.hint];
        if (to == c.shown) continue;
        size_t bytes = g_pad[c.hint].size() * 2;
        if (!mem::IsCommitted(c.va) || !mem::IsCommitted(c.va + uint32_t(bytes) - 1)) continue;
        uint8_t* at = mem::Base() + c.va;
        // only where what was written still is (the memory may be something else by now)
        std::u16string was = c.shown;
        was.resize(g_pad[c.hint].size(), u'\0');
        if (std::memcmp(at, was.data(), bytes) != 0) continue;
        std::u16string put = to;
        put.resize(g_pad[c.hint].size(), u'\0');
        std::memcpy(at, put.data(), bytes);
        c.shown = to;
    }
}

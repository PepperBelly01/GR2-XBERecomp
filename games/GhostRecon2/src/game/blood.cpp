// Blood (the overlay's option, on by default): hits on soldiers show blood, with Summit Strike's own blood effect from
// the player's Summit Strike disc in assets (a launcher's release: both games in one assets folder).
// Ghost Recon 2's hit handler (0x5C5E0) plays effect 0x11, the mission's HumanShotEffect, but every GR2 mission's
// effects\*.sfx sets it NONE and its disc has no blood files: data, not code. Summit Strike (same code, 0x5C770) names
// blood_hit_day.cbo in its own missions' .sfx; that and the 7 files it uses are on its disc only.
// At start (before boot) those 8 files are copied from Summit Strike's disc into overrides\effects beside the exe,
// where GR2 finds them (the SDK lists overrides-only files in d:\effects for its resource index). While the option is
// on, PatchFile sets HumanShotEffect to blood_hit_day.cbo in the .sfx files (on D: and their Z: cache copies); off,
// the disc's own come back. Takes effect the next start. Without Summit Strike's disc, nothing changes.
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "app/app.h"
#include "core/log.h"

namespace fs = std::filesystem;

namespace {

constexpr uint32_t kSummitStrike = 0x5553004D;
constexpr const char* kFiles[] = {"blood_hit_day.cbo",          "blood_spray_visibleatdistance.eft",
                                  "blood_spray_cloud_day.eft",  "blood_spray_up_day.eft",
                                  "fx_BloodAnim3by3.xpr",       "fx_bloodCloud_vis_in_dist.xpr",
                                  "fx_blood_cloud.xpr",         "fx_blood_justOneDrop.xpr"};
constexpr char kNone[] = "<HumanShotEffect>NONE</HumanShotEffect>";
constexpr char kBlood[] = "<HumanShotEffect>blood_hit_day.cbo</HumanShotEffect>";

bool g_ready = false;  // the 8 files are in overrides\effects

bool On() {
    for (size_t i = 0; i < app::kGame.values.size(); i++)
        if (!std::strcmp(app::kGame.values[i].key, "blood")) return app::Value(i) > 0.5f;
    return false;
}

bool IsSfx(const char* path) {
    size_t n = std::strlen(path);
    return n > 12 && _strnicmp(path, "effects\\", 8) == 0 && _stricmp(path + n - 4, ".sfx") == 0;
}

}  // namespace

// GameInfo::init: the files from Summit Strike's disc, copied once (kept while they match in size)
void BloodInit() {
    fs::path dir, iso;
    if (!app::FindOtherGame(kSummitStrike, dir, iso)) {
        LOGR("blood: no Summit Strike disc in assets, no blood");
        return;
    }
    fs::path out = app::DataDir() / "overrides" / "effects";
    std::error_code ec;
    fs::create_directories(out, ec);
    int copied = 0;
    for (const char* name : kFiles) {
        std::vector<uint8_t> data;
        if (!app::ReadOtherGameFile(dir, iso, (std::string("effects\\") + name).c_str(), data) || data.empty()) {
            LOGW("blood: %s is not on the Summit Strike disc", name);
            return;
        }
        fs::path file = out / name;
        if (fs::file_size(file, ec) == data.size() && !ec) continue;
        std::ofstream f(file, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
        if (!f) {
            LOGW("blood: could not write %s", file.string().c_str());
            return;
        }
        copied++;
    }
    g_ready = true;
    LOGR("blood: Summit Strike's blood files from %s (%d copied), blood %s",
         (iso.empty() ? dir : iso).string().c_str(), copied, On() ? "on" : "off");
}

// from prompts.cpp's PatchFile / PatchWants: the missions' effect sets
bool BloodWants(const char* path) { return IsSfx(path); }

bool BloodPatch(const char* path, std::vector<uint8_t>& data) {
    if (!IsSfx(path)) return false;
    if (!g_ready) return false;  // no Summit Strike disc: the game's own, untouched
    // off: true with the disc's own .sfx, written back over an earlier patch
    if (!On()) return true;
    std::string text(data.begin(), data.end());
    size_t at = text.find(kNone);
    if (at == std::string::npos) return true;
    text.replace(at, sizeof(kNone) - 1, kBlood);
    data.assign(text.begin(), text.end());
    return true;
}

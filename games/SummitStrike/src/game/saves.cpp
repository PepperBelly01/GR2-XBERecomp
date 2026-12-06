// Per-profile mid-mission saves (2026-12-06, the user): GR2's saves.cpp at Summit Strike's addresses (the game
// object's fields 4 bytes later). The game keeps every save game in one list on U: (XCreateSaveGame folders), with
// no profile in it: a new profile's campaign offered another profile's mid-mission save, and two
// profiles saving under the same name shared one folder. A save's type comes from its name (0x111B00): "Q_..." 1,
// "C_..." 2 (campaign), anything else 0 (a profile). Here:
// - The profile in use: the one the player chose (the game object's +0x944; the profile screen reads every profile it
//   shows while the player scrolls, so a read does not tell).
// - A type 1 or 2 save written while a profile is in use goes to a folder of its own for that profile: the folder
//   name hash (0x141AA9, XAPI: h = h * 65536 + c mod 2^48 - 59 over the name, 12 hex digits) also takes in the
//   profile's name. The folder and its profile are kept in hdd\save_owners.txt (outside the Xbox drives).
// - The save list (0x111610, through find first 0x1119D0 / find next 0x1118D0) skips a type 1 or 2 save that belongs
//   to another profile. Saves from before (no owner) still show for every profile.
// - Deleting a save (0x111E20) removes the folder the list found, not the one its name hashes to. Deleting a
//   profile also removes its mid-mission saves.
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>

#include "core/log.h"
#include "kernel/kernel.h"
#include "xdk/hle.h"

namespace fs = std::filesystem;

namespace {

constexpr uint32_t kFindDir = 0x140;   // XGAME_FIND_DATA: szSaveGameDirectory ("U:\<folder>\")
constexpr uint32_t kFindName = 0x244;  // szSaveGameName (UTF-16)

std::mutex g_lock;
constexpr uint32_t kGame = 0x5D8528;               // the game object pointer (GR2: 0x5B7434; the menus read it, 0x338F1B)
std::u16string g_profile;                     // the profile in use, empty until one is chosen
std::map<std::string, std::string> g_owners;  // folder -> profile
bool g_loaded = false;
int g_mix = 0;            // > 0 while a type 1 / 2 save is created: the folder hash takes in the profile
std::string g_force;      // while a save is deleted: its folder, as the list found it

std::string Utf8(const std::u16string& s) {
    std::string o;
    for (char16_t c : s) o += c < 0x80 ? char(c) : '?';
    return o;
}

std::u16string Wide(uint32_t p, uint32_t max = 128) {
    std::u16string s;
    if (!p) return s;
    for (uint32_t i = 0; i < max; i++) {
        char16_t c = kernel::R16(p + i * 2);
        if (!c) break;
        s += c;
    }
    return s;
}

std::string Narrow(uint32_t p, uint32_t max = 260) { return p ? kernel::ReadCString(p, max) : std::string(); }

// "U:\1DD2A2977BD2\" -> "1DD2A2977BD2"
std::string FolderOf(const std::string& path) {
    std::string s = path;
    while (!s.empty() && (s.back() == '\\' || s.back() == '/')) s.pop_back();
    size_t at = s.find_last_of("\\/:");
    return at == std::string::npos ? s : s.substr(at + 1);
}

int TypeOf(const std::u16string& name) {
    if (name.size() >= 2 && name[1] == u'_') {
        if (name[0] == u'Q') return 1;
        if (name[0] == u'C') return 2;
    }
    return 0;
}

fs::path OwnersFile() {
    // U: is <hdd>\E\UDATA\<title id>: the file sits in <hdd>, which the game can't see
    fs::path u = kernel::ResolvePath("\\??\\U:\\", 0);
    if (u.empty()) return {};
    while (!u.empty() && !u.has_filename()) u = u.parent_path();
    return u.parent_path().parent_path().parent_path() / "save_owners.txt";
}

void Load() {
    if (g_loaded) return;
    fs::path f = OwnersFile();
    if (f.empty()) return;
    g_loaded = true;
    std::ifstream in(f);
    std::string line;
    while (std::getline(in, line)) {
        size_t tab = line.find('\t');
        if (tab != std::string::npos) g_owners[line.substr(0, tab)] = line.substr(tab + 1);
    }
    LOGR("saves: %zu saves have a profile (%s)", g_owners.size(), f.string().c_str());
}

void Save() {
    fs::path f = OwnersFile();
    if (f.empty()) return;
    std::ofstream out(f, std::ios::trunc);
    for (auto& [folder, profile] : g_owners) out << folder << '\t' << profile << '\n';
}

// XAPI's save folder name (0x141AA9): h = h * 65536 + c mod 2^48 - 59 over the name, as 12 hex digits
std::string FolderHash(const std::u16string& s) {
    const uint64_t p = (1ull << 48) - 59;
    uint64_t h = 0;
    for (char16_t c : s) h = (h * 65536 + c) % p;  // h < 2^48: no overflow
    static const char kHex[] = "0123456789ABCDEF";
    std::string folder(12, '0');
    for (int i = 0; i < 12; i++) folder[11 - i] = kHex[(h >> (i * 4)) & 0xF];
    return folder;
}

// profiles deleted, whose mid-mission saves go too once the profile is really gone (checked at the next list
// rebuild: an overwrite may delete a save and write it again straight after)
std::set<std::string> g_deleted_profiles;

void RemoveSavesOfDeletedProfiles() {
    if (g_deleted_profiles.empty()) return;
    bool changed = false;
    for (const std::string& owner : g_deleted_profiles) {
        std::u16string wide(owner.begin(), owner.end());
        std::string own = kernel::ResolvePath("\\??\\U:\\" + FolderHash(wide), 0);
        std::error_code ec;
        if (own.empty() || fs::exists(own, ec)) {
            LOGR("saves: profile \"%s\" is back, its saves stay", owner.c_str());
            continue;
        }
        for (auto it = g_owners.begin(); it != g_owners.end();) {
            if (it->second != owner) {
                ++it;
                continue;
            }
            std::string host = kernel::ResolvePath("\\??\\U:\\" + it->first, 0);
            uintmax_t n = host.empty() ? 0 : fs::remove_all(host, ec);
            LOGR("saves: profile \"%s\" deleted, its save %s too: %s", owner.c_str(), it->first.c_str(),
                 ec ? ec.message().c_str() : (n ? "removed" : "not found"));
            it = g_owners.erase(it);
            changed = true;
        }
    }
    g_deleted_profiles.clear();
    if (changed) Save();
}

bool Guest(uint32_t p) { return p >= 0x10000 && p < 0x4000000; }

// the profile chosen: the game object's +0x944 (+0x948 is the one the profile screen shows while the player scrolls;
// chosen at 0xA1F6D / 0xA2027 / 0xA227D), its name at [[profile + 4] + 4] (compared so at 0xA1E58)
void Refresh() {
    uint32_t game = kernel::R32(kGame);
    if (!Guest(game)) return;
    uint32_t profile = kernel::R32(game + 0x944);
    if (!Guest(profile) || !Guest(kernel::R32(profile + 4))) return;
    uint32_t name = kernel::R32(kernel::R32(profile + 4) + 4);
    if (!Guest(name)) return;
    std::u16string s = Wide(name, 32);
    if (s.empty() || s == g_profile) return;
    g_profile = s;
    LOGR("saves: profile in use \"%s\"", Utf8(s).c_str());
}

// another profile's mid-mission save: left out of the list
bool Hidden(uint32_t data) {
    std::u16string name = Wide(data + kFindName);
    if (!TypeOf(name)) return false;
    std::lock_guard<std::mutex> lock(g_lock);
    Load();
    Refresh();
    auto it = g_owners.find(FolderOf(Narrow(data + kFindDir)));
    return it != g_owners.end() && it->second != Utf8(g_profile);
}

}  // namespace

// the save folder's name from the save's name
X86_EXTERN_FUNC(__imp__sub_00141AA9);
X86_FUNC(sub_00141AA9) {
    uint32_t sp = ctx.esp, name = kernel::R32(sp + 4), out = kernel::R32(sp + 8);
    std::string force;
    std::u16string profile;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        force = g_force;
        if (g_mix > 0) profile = g_profile;
    }
    if (force.empty() && profile.empty()) return __imp__sub_00141AA9(ctx, base);
    std::string folder = force.empty() ? FolderHash(Wide(name) + u"|" + profile) : force;
    for (size_t i = 0; i < folder.size(); i++) X86_MEM8(out + i) = uint8_t(folder[i]);
    X86_MEM8(out + folder.size()) = 0;
    ctx.esp += 4 + 12;  // stdcall, 3 arguments
}

// the game's save open: this = a list entry; drive letter, name, disposition, type
X86_EXTERN_FUNC(__imp__sub_00111D50);
X86_FUNC(sub_00111D50) {
    uint32_t sp = ctx.esp, entry = ctx.ecx;
    std::u16string name = Wide(kernel::R32(sp + 8));
    uint32_t type = kernel::R32(sp + 16);
    bool mix;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        Load();
        Refresh();
        mix = type != 0 && !g_profile.empty();
        if (mix) g_mix++;
    }
    __imp__sub_00111D50(ctx, base);
    uint32_t r = ctx.eax;
    std::string folder = FolderOf(Narrow(entry + 0x100));
    std::lock_guard<std::mutex> lock(g_lock);
    if (mix) {
        g_mix--;
        if (r == 0 && !folder.empty() && g_owners[folder] != Utf8(g_profile)) {
            g_owners[folder] = Utf8(g_profile);
            Save();
        }
    }
    LOGR("saves: save \"%s\" type %u in %s, profile \"%s\": result %u", Utf8(name).c_str(), type, folder.c_str(),
         mix ? Utf8(g_profile).c_str() : "(shared)", r);
    ctx.eax = r;
}

// the save list rebuilt (this = the save manager)
X86_EXTERN_FUNC(__imp__sub_00111610);
X86_FUNC(sub_00111610) {
    {
        std::lock_guard<std::mutex> lock(g_lock);
        RemoveSavesOfDeletedProfiles();  // before the list is read: the saves gone from it too
    }
    __imp__sub_00111610(ctx, base);
}

// a save deleted (this = its list entry): the folder the list found. A profile deleted takes its mid-mission saves
// with it (the user): their folders are removed on the host at the next list rebuild, if the profile is still gone.
X86_EXTERN_FUNC(__imp__sub_00111E20);
X86_FUNC(sub_00111E20) {
    std::string folder = FolderOf(Narrow(ctx.ecx + 0x100));
    std::u16string name = Wide(ctx.ecx);
    bool profile = kernel::R32(ctx.ecx + 0x210) == 0 && !TypeOf(name);
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_force = folder;
    }
    __imp__sub_00111E20(ctx, base);
    uint32_t r = ctx.eax;
    std::lock_guard<std::mutex> lock(g_lock);
    g_force.clear();
    Load();
    bool changed = g_owners.erase(folder) != 0;
    LOGR("saves: deleted %s (\"%s\"): result %u", folder.c_str(), Utf8(name).c_str(), r);
    if (profile && r == 0 && !name.empty()) g_deleted_profiles.insert(Utf8(name));
    if (changed) Save();
    ctx.eax = r;
}

// the save list's find first and find next (this = the finder, argument = XGAME_FIND_DATA): another profile's
// mid-mission saves are skipped
X86_EXTERN_FUNC(__imp__sub_001118D0);
X86_FUNC(sub_001118D0) {
    uint32_t sp = ctx.esp, finder = ctx.ecx, data = kernel::R32(sp + 4), ret = kernel::R32(sp);
    for (;;) {
        __imp__sub_001118D0(ctx, base);
        if (!(ctx.eax & 0xFF) || !Hidden(data)) return;
        // again, as the same call
        ctx.esp = sp;
        ctx.ecx = finder;
        kernel::W32(sp, ret);
        kernel::W32(sp + 4, data);
    }
}

X86_EXTERN_FUNC(__imp__sub_001119D0);
X86_FUNC(sub_001119D0) {
    uint32_t sp = ctx.esp, finder = ctx.ecx, data = kernel::R32(sp + 4), ret = kernel::R32(sp);
    __imp__sub_001119D0(ctx, base);
    if (!(ctx.eax & 0xFF) || !Hidden(data)) return;
    ctx.esp = sp;
    ctx.ecx = finder;
    kernel::W32(sp, ret);
    kernel::W32(sp + 4, data);
    sub_001118D0(ctx, base);  // the next one this profile may see
}

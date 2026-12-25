// The game in assets: its files, or a disc image (.iso) with this executable's xbe on it. The xbe must be the one
// this executable was recompiled from; another release's would run its own data under this code.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <string_view>

#include "app/app.h"
#include "core/log.h"
#include "image_symbols.h"
#include "kernel/crypto.h"
#include "kernel/disc.h"
#include "xbe/xbe.h"

extern const char kImageSha1[];  // the xbe recompiled into this executable, written by CMake

namespace app {

namespace {

namespace fs = std::filesystem;

// assets beside the exe or in any folder above it (the build output)
fs::path FindAssets() {
    auto dir = ExeDir();
    std::error_code ec;
    for (int i = 0; i < 6; i++) {
        if (fs::is_directory(dir / "assets", ec)) return dir / "assets";
        if (!dir.has_parent_path() || dir.parent_path() == dir) break;
        dir = dir.parent_path();
    }
    return {};
}

// the xbe this executable was recompiled from, or another release of it with its own config
bool Runs(const std::string& sha) {
    if (sha == kImageSha1) return true;
    for (auto& [xbe, release] : kGame.releases)
        if (std::string_view(xbe) == IMAGE_XBE && sha == release) return true;
    return false;
}

bool ReadHostFile(const fs::path& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}

// assets and the folders in it (one assets folder for several games: each extracted in its own folder), and the disc
// images in any of them, each sorted; the one copy named with option instead, when it is
void AssetCopies(std::vector<fs::path>& dirs, std::vector<fs::path>& isos, const wchar_t* option) {
    std::error_code ec;
    if (fs::path copy = Argument(option); !copy.empty()) {
        (fs::is_directory(copy, ec) ? dirs : isos).push_back(copy);
        return;
    }
    fs::path assets = FindAssets();
    if (!assets.empty()) {
        dirs.push_back(assets);
        for (auto& e : fs::directory_iterator(assets, ec))
            if (e.is_directory(ec)) dirs.push_back(e.path());
        std::sort(dirs.begin() + 1, dirs.end());
    }
    for (const fs::path& dir : dirs)
        for (auto& e : fs::directory_iterator(dir, ec)) {
            std::wstring ext = e.path().extension().wstring();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](wchar_t c) { return wchar_t(std::towlower(c)); });
            if (ext == L".iso" && e.is_regular_file(ec)) isos.push_back(e.path());
        }
    std::sort(isos.begin(), isos.end());
}

uint32_t TitleIdOf(const std::vector<uint8_t>& xbe) {
    xbe::Image image;
    std::string error;
    return image.Parse(xbe, error) ? image.title_id : 0;
}

}  // namespace

std::string Sha1(const std::vector<uint8_t>& data) {
    alignas(8) uint8_t ctx[128];
    uint8_t digest[20];
    crypto::ShaInit(ctx);
    crypto::ShaUpdate(ctx, data.data(), data.size());
    crypto::ShaFinal(ctx, digest);
    std::string hex;
    for (uint8_t b : digest) {
        hex += "0123456789abcdef"[b >> 4];
        hex += "0123456789abcdef"[b & 15];
    }
    return hex;
}

bool FindOtherGame(uint32_t title_id, fs::path& dir, fs::path& iso) {
    std::vector<fs::path> dirs, isos;
    AssetCopies(dirs, isos, L"--other-game");
    std::vector<uint8_t> xbe;
    for (const fs::path& d : dirs)
        if (ReadHostFile(d / IMAGE_XBE, xbe) && TitleIdOf(xbe) == title_id) {
            dir = d;
            return true;
        }
    for (const fs::path& path : isos) {
        kernel::Disc disc;
        std::string error;
        if (disc.Open(path, error) && disc.Load(IMAGE_XBE, xbe) && TitleIdOf(xbe) == title_id) {
            iso = path;
            return true;
        }
    }
    return false;
}

bool ReadOtherGameFile(const fs::path& dir, const fs::path& iso, const char* path, std::vector<uint8_t>& out) {
    if (!iso.empty()) {
        kernel::Disc disc;
        std::string error;
        return disc.Open(iso, error) && disc.Load(path, out);
    }
    return ReadHostFile(dir / path, out);
}

bool FindGame(GameFiles& game, std::wstring* why) {
    auto refuse = [&](const std::wstring& text) {
        if (why) *why = text;
        else MessageBoxW(nullptr, text.c_str(), kGame.short_title, MB_ICONERROR);
        return false;
    };
    const fs::path copy = Argument(L"--game");
    const std::wstring wanted = kGame.title;
    try {
        (void)copy.string();  // the log and the kernel's files take paths in the system's code page
    } catch (const std::system_error&) {
        return refuse(L"The path to your copy has letters the game cannot read. Move it to a folder with plain letters "
                      L"in its name, then choose it again.");
    }
    std::vector<fs::path> dirs, isos;
    AssetCopies(dirs, isos, L"--game");

    // the first copy with this xbe wins, the extracted files before any image; another release is kept to offer,
    // another game (its own title id) passed over
    GameFiles other;
    std::unique_ptr<kernel::Disc> other_disc;
    fs::path other_name;
    bool another_game = false;
    auto consider = [&](const fs::path& dir, const fs::path& name, std::vector<uint8_t> xbe,
                        std::unique_ptr<kernel::Disc> disc) {
        std::string sha = Sha1(xbe);
        bool match = Runs(sha);
        if (!match && kGame.title_id) {
            uint32_t id = TitleIdOf(xbe);
            if (id != kGame.title_id) {
                LOGR("Game: %s in %s is another game (title id %08X)", IMAGE_XBE, name.string().c_str(), id);
                another_game = true;
                return false;
            }
        }
        LOGR("Game: %s in %s, sha1 %s%s", IMAGE_XBE, name.string().c_str(), sha.c_str(), match ? "" : ", another release");
        if (match) {
            game = {dir, std::move(xbe)};
            kernel::MountDisc(std::move(disc));
            return true;
        }
        if (other_name.empty()) {
            other = {dir, std::move(xbe)};
            other_disc = std::move(disc);
            other_name = name;
        }
        return false;
    };

    std::vector<uint8_t> xbe;
    for (const fs::path& dir : dirs)
        if (ReadHostFile(dir / IMAGE_XBE, xbe) && consider(dir, dir, std::move(xbe), nullptr)) return true;
    for (const fs::path& iso : isos) {
        auto disc = std::make_unique<kernel::Disc>();
        std::string error;
        if (!disc->Open(iso, error)) {
            LOGW("game: %s: %s", iso.string().c_str(), error.c_str());
            continue;
        }
        if (!disc->Load(IMAGE_XBE, xbe)) {
            LOGW("game: %s has no %s", iso.string().c_str(), IMAGE_XBE);
            continue;
        }
        if (consider(iso.parent_path(), iso, std::move(xbe), std::move(disc))) return true;
    }

    if (other_name.empty()) {
        if (copy.empty()) return refuse(kGame.missing);
        if (another_game) return refuse(L"This copy is another game. Choose " + wanted + L".");
        return refuse(L"This is not an Xbox disc image (.iso), or a folder with the game's default.xbe in it.");
    }
    if (why) return refuse(L"This is a different release of " + wanted + L" than this port was made from.");
    std::wstring text = other_name.filename().wstring() +
                        L" is a different release of the game than this build was made from, and will most likely "
                        L"crash.\n\nStart it anyway?";
    if (MessageBoxW(nullptr, text.c_str(), kGame.short_title, MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES) return false;
    game = std::move(other);
    kernel::MountDisc(std::move(other_disc));
    return true;
}

}  // namespace app

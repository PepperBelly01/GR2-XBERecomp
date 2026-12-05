// The prompts that name the Start button in words say ENTER (as AARoaS; a PC port: Enter is the menus' A and Start,
// core/keyboard.cpp): "Please press START to begin." (the title screen) and "Press START to close." in
// shell\strings_x.res (UTF-16). The title screen lays its text out as the file loads, so changing it in memory came
// too late; the file is changed instead as the game first opens it (GameInfo::patch_file: the result is kept in
// overrides\ beside the exe, made from the player's own disc; the game's files are not touched). ENTER is as long as
// START, so nothing else in the file moves.
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

namespace {

const char16_t* const kPrompts[] = {u"Please press START to begin.", u"Press START to close."};

bool Same(const char* a, const char* b) {
    for (; *a && *b; a++, b++)
        if (std::tolower(uint8_t(*a)) != std::tolower(uint8_t(*b))) return false;
    return *a == *b;
}

}  // namespace

bool BloodPatch(const char* path, std::vector<uint8_t>& data);  // blood.cpp: the missions' .sfx
bool BloodWants(const char* path);

// GameInfo::patch_file (game_info.cpp): the disc's file at path, changed in data; true when it was
bool PatchFile(const char* path, std::vector<uint8_t>& data) {
    if (BloodWants(path)) return BloodPatch(path, data);
    if (!Same(path, "shell\\strings_x.res")) return false;
    bool changed = false;
    for (const char16_t* p : kPrompts) {
        std::u16string text(p);
        size_t bytes = text.size() * 2, word = text.find(u"START") * 2;
        for (size_t o = 0; o + bytes <= data.size(); o += 2) {
            if (std::memcmp(&data[o], text.data(), bytes) != 0) continue;
            std::memcpy(&data[o + word], u"ENTER", 10);
            changed = true;
        }
    }
    return changed;
}

// GameInfo::patch_wants: only these files are read whole to be offered to PatchFile (every disc file was: a slow start)
bool PatchWants(const char* path) { return Same(path, "shell\\strings_x.res") || BloodWants(path); }

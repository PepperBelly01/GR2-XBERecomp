#include <cctype>
#include <cmath>
#include <string_view>

#include "app/app.h"
#include "audio/audio.h"

// the overlay's Language choices and their Xbox language codes (XC_LANGUAGE)
static const char* const kLanguageNames[] = {"English", "French", "German", "Italian", "Spanish"};
static uint32_t Language() {
    static const uint32_t kCodes[] = {1, 4, 3, 6, 5};
    for (size_t i = 0; i < app::kGame.values.size(); i++) {
        if (std::string_view(app::kGame.values[i].key) != "language") continue;
        int v = int(app::Value(i) + 0.5f);
        return kCodes[v < 0 || v > 4 ? 0 : v];
    }
    return 1;
}

// the overlay's Audio volumes (audio/audio.h): GR2's wave banks in d:\sound say what a sound is. Voices: friendly_voice
// (fv*.xwb, one per language) and enemy_voice (ev.xwb); music.xwb; effects: base_fx and cached_fx (guns, explosions,
// impacts, the distant battle, vehicles, all their loops too); streamed_fx and streamed_dvd, long sounds
// streamed from the disc (the rain among them: user, 2026-12-07), as ambient
static int SoundCategory(const char* path) {
    std::string_view p(path);
    size_t slash = p.find_last_of("\\/");
    std::string_view name = slash == std::string_view::npos ? p : p.substr(slash + 1);
    auto is = [&](std::string_view prefix) {
        if (name.size() < prefix.size()) return false;
        for (size_t i = 0; i < prefix.size(); i++)
            if (std::tolower(static_cast<unsigned char>(name[i])) != prefix[i]) return false;
        return true;
    };
    if (name.size() < 4 || (name.substr(name.size() - 4) != ".xwb" && name.substr(name.size() - 4) != ".XWB"))
        return audio::kSoundOther;
    if (is("fv") || is("ev.")) return audio::kSoundVoice;
    if (is("music")) return audio::kSoundMusic;
    if (is("streamed_")) return audio::kSoundAmbient;
    if (is("base_fx") || is("cached_fx")) return audio::kSoundEffects;
    return audio::kSoundOther;
}

// the slider's key for each category, in percent
static float SoundLevel(int category) {
    static const char* const kKeys[] = {nullptr, "volume_effects", "volume_ambient", "volume_voice", "volume_music",
                                        "volume_reverb"};
    static int index[audio::kSoundCategories] = {-2, -2, -2, -2, -2, -2};  // -2 not looked up yet, -1 none
    if (category <= 0 || category >= audio::kSoundCategories) return 1.0f;
    if (index[category] == -2) {
        index[category] = -1;
        for (size_t i = 0; i < app::kGame.values.size(); i++)
            if (std::string_view(app::kGame.values[i].key) == kKeys[category]) index[category] = int(i);
    }
    return index[category] < 0 ? 1.0f : app::Value(size_t(index[category])) / 100.0f;
}


// The 2D (menus, HUD, full screen passes) is drawn by screen space vertex programs: oPos.xy = v0.xy * c0.xy + c0.zw
// (D3D c0 = hardware 96, (2, -2, -1, 1) for 0..1 screen coordinates), then the viewport. Its text is drawn by a 3D
// program through a fixed text camera: at the origin looking down +x (hardware 3, the clip w row, = (1, 0, 0, 0)),
// the letters at x = 1. Both are told to the runtime to keep them 4:3 on a 16:9 frame (gpu/screen2d.h)
static bool TextCamera(const float (*vsc)[4]) {
    const float* w = vsc[3];
    return w[0] == 1 && w[1] == 0 && w[2] == 0 && w[3] == 0 && vsc[0][0] == 0;
}

static bool CanvasProgram(const float (*vsc)[4], bool screen_space, const float* v0, float* clip) {
    if (screen_space) {
        const float* c0 = vsc[96];
        if (c0[0] == 0 || c0[1] == 0) return false;
        if (!v0) return true;
        clip[0] = v0[0] * c0[0] + c0[2];
        clip[1] = v0[1] * c0[1] + c0[3];
        return true;
    }
    if (!TextCamera(vsc)) return false;
    if (!v0) return true;
    auto dot = [&](int r) { return v0[0] * vsc[r][0] + v0[1] * vsc[r][1] + v0[2] * vsc[r][2] + v0[3] * vsc[r][3]; };
    float w = dot(3);
    if (w <= 0) return false;
    clip[0] = dot(0) / w;
    clip[1] = dot(1) / w;
    return true;
}

bool WorldTag(uint64_t texture, const float* uv, const float* box);  // widescreen.cpp
void MovementPad(int port, input::Pad& pad);  // movement.cpp (and name_entry.cpp's wheel)
bool PatchFile(const char* path, std::vector<uint8_t>& data);  // prompts.cpp
bool PatchWants(const char* path);  // prompts.cpp
void MenuMouseUi(double fps);  // menu_mouse.cpp
bool KeyIconSwap(uint64_t key, const float box[4], bool boxed);  // key_icons.cpp
void BloodInit();  // blood.cpp

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Tom Clancy's Ghost Recon 2",               // window and splash
    .short_title = L"Ghost Recon 2",              // message boxes
    .name = L"GhostRecon2",                     // window classes, crash dumps, handover event
    .log = "gr2",                          // log file prefix
    .settings = "settings.toml",          // settings file beside the exe, or beside the launcher
    .launcher = L"GR2Launcher.exe",       // GR2Launcher.exe above this folder: it holds the compiler and settings both games share
    .title_id = 0x55530005,               // Ghost Recon 2 (Summit Strike 0x5553004D shares assets)
    .splash = L"splash",                  // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe with its folders beside it.",
    .images = {{"default.xbe", "GhostRecon2"}},  // each recompiled xbe and its exe, for title launches
    .options = {},                        // game settings kept in the settings file
    .fov = 90,                            // the world camera's horizontal angle (0x360E0: 1.571 rad), the Field of View slider's default
    .screen_2d = true,                    // HUD, menus and text are 4:3 screen space 2D: kept 4:3 on a 16:9 frame
    .canvas_program = CanvasProgram,     // ... drawn by screen space vertex programs
    .canvas_tag = WorldTag,               // widescreen.cpp: objective markers placed where the game puts them
    .canvas_side = 0.5f,                  // the weapon selector's pieces reach a third out: kept in the middle
    .canvas_inset_menu = true,            // the pause menu's panel, inset from the edges, starts a menu
    .canvas_world = false,                // the radar's turning markers and ammo digits moved: taken for world tags, centred
    .canvas_runs = false,                 // a large layer among the HUD pieces pulled the radar and ammo into the middle
    .canvas_band_menu = false,            // the scope overlay's bands made a menu of the frame: HUD to the middle
    .skip_intros = true,                  // intro.cpp ends the boot movies with Settings::skip_intros
    .ambient_occlusion = true,            // widescreen.cpp arms AO with the world camera's projection
    .ao_radius = 1.5f,                    // AO reach: the world is in metres
    .sound_fade_past_max = true,          // 3D sounds fade out past their max distance (the distant battle; dsound.cpp)
    .ao_smoke_mask = true,                // AO laid at the world's end, under a mask of the smoke (d3d8.cpp)
    .ao_program_fog = 13,                 // AO fades with the world programs' fog: c13 (hardware) = start, end metres
    // keyboard and mouse on port 0 (input.h), from the game's Controller Setup (Default scheme): LT Reference Map, RT
    // Fire, left stick Move (click Action), right stick Look (click Zoom), Y Command / Lock / Range, X Vision, B
    // Inventory, A Reload, black Team Regroup / Gun Camera, white Toggle Fire / Designate Target, d-pad left/right Peek,
    // up/down Stance, back Scoreboard, start START. Analog: 0 A 1 B 2 X 3 Y 4 black 5 white 6 LT 7 RT; Button: 0-3
    // d-pad up down left right, 4 start, 5 back, 6 left thumb, 7 right thumb. Virtual keys: 0x01 left mouse, 0x02
    // right, 0x04 middle, 0x0D Enter, 0x09 Tab, 0x1B Escape, 0x20 Space, 0xA2 left Ctrl
    .key_actions = {{"Move Forward", input::PadTarget::LeftStick, 0, {'W', 0}},
                    {"Move Back", input::PadTarget::LeftStick, 1, {'S', 0}},
                    {"Move Left", input::PadTarget::LeftStick, 2, {'A', 0}},
                    {"Move Right", input::PadTarget::LeftStick, 3, {'D', 0}},
                    {"Fire", input::PadTarget::Analog, 7, {0x01, 0}},
                    {"Zoom", input::PadTarget::Button, 7, {0x02, 0}},
                    {"Reload", input::PadTarget::Analog, 0, {'R', 0}},
                    {"Inventory", input::PadTarget::Analog, 1, {0x04, 0}},
                    {"Vision", input::PadTarget::Analog, 2, {'N', 0}},
                    {"Command / Lock / Range", input::PadTarget::Analog, 3, {'G', 0}},
                    {"Team Regroup / Gun Camera", input::PadTarget::Analog, 4, {'T', 0}},
                    {"Toggle Fire / Designate Target", input::PadTarget::Analog, 5, {'B', 0}},
                    {"Action", input::PadTarget::Button, 6, {'F', 0x0D}},
                    {"Peek Left", input::PadTarget::Button, 2, {'Q', 0}},
                    {"Peek Right", input::PadTarget::Button, 3, {'E', 0}},
                    {"Stance Up", input::PadTarget::Button, 0, {'C', 0}},
                    {"Stance Down", input::PadTarget::Button, 1, {'X', 0}},
                    {"Reference Map", input::PadTarget::Analog, 6, {0xA2, 0}},
                    {"Scoreboard", input::PadTarget::Button, 5, {0x09, 0}},
                    {"Pause Menu", input::PadTarget::Button, 4, {0x1B, 0}},
                    {"Toggle HUD", input::PadTarget::Game, 0, {'H', 0}},  // hooks.cpp: the overlay's Hide HUD
                    {"Run", input::PadTarget::Game, 1, {0xA0, 0}},        // movement.cpp: Walk is the keys' own speed
                    {"Slow Walk", input::PadTarget::Game, 2, {0x20, 0}},
                    {"First / Third Person", input::PadTarget::Game, 3, {'P', 0}},  // camera_view.cpp
                    {"Swap Shoulder", input::PadTarget::Game, 4, {'V', 0}},  // the user's own set, 2026-12-02
                    {"Primary Weapon", input::PadTarget::Game, 5, {'1', 0}},  // menus.cpp InventoryKeysFrame
                    {"Secondary Weapon", input::PadTarget::Game, 6, {'2', 0}},
                    {"Explosives", input::PadTarget::Game, 7, {'3', 0}},
                    {"Equipment", input::PadTarget::Game, 8, {'4', 0}}},
    .values = {{"shoulder_offset_right", "Right Shoulder Offset", "Camera", 0.0f, 0.25f, 0.01f, 0.0f, "+%.2f m",
                "How much further out to the right the camera sits over the right shoulder. 0 is the game's own."},
               {"shoulder_offset_left", "Left Shoulder Offset", "Camera", 0.0f, 0.25f, 0.01f, 0.0f, "+%.2f m",
                "How much further out to the left the camera sits over the left shoulder (Swap Shoulder). 0 mirrors the "
                "game's right shoulder."},  // camera_view.cpp
               // hooks.cpp, the frame limiter: the game's tuning value modelProjSizeScale
               {"detail_distance", "Level of Detail", "Graphics", 1.0f, 8.0f, 0.25f, 1.0f, "%.2fx",
                "How far out trees, buildings and objects keep their full detail before simpler models take over or "
                "they stop being drawn. 1x is the game's own."},
               {"grass_reach", "Grass Distance", "Graphics", 1.0f, 8.0f, 0.25f, 1.0f, "%.2fx",  // grass.cpp
                "How far out grass is drawn before it fades away. 1x is the game's own."},
               {"grass_ao_distance", "Grass AO Distance", "Graphics", 1.0f, 8.0f, 0.5f, 1.0f, "%.1fx",  // hooks.cpp
                "How far out grass is drawn solid (cut out, with depth), which ambient occlusion needs; past it the "
                "grass is only blended in. 1x is the game's own, 10 m."},
               // camera_view.cpp, beside the shoulder offsets in the overlay (Graphics is listed apart)
               {"camera_height", "Camera Height", "Camera", -0.3f, 0.5f, 0.01f, 0.0f, "%+.2f m",
                "How much higher (+) or lower (-) the third person camera sits. 0 is the game's own."},
               {"camera_distance", "Camera Distance", "Camera", -0.75f, 1.5f, 0.05f, 0.0f, "%+.2f m",
                "How much further back (+) or closer (-) the third person camera sits. 0 is the game's own, 1.25 m "
                "behind."},
               // blood.cpp: Summit Strike's blood effect, from its disc in assets
               {"blood", "Blood", "Graphics", 0.0f, 1.0f, 1.0f, 1.0f, nullptr,
                "Blood on hits, with Summit Strike's own blood effect. Needs the Summit Strike disc in the assets "
                "folder. Takes effect the next start.", true},
               // hooks.cpp: the game's shadow fade distances
               {"shadow_distance", "Shadow Distance", "Graphics", 1.0f, 8.0f, 0.5f, 1.0f, "%.1fx",
                "How far out shadows of vehicles, objects and soldiers are drawn before they fade away. 1x is the "
                "game's own (10 to 20 m)."},
               // the volumes by kind of sound (SoundCategory, SoundLevel, top of the file), in the overlay's Audio
               {"volume_effects", "Effects Volume", "Audio", 0.0f, 100.0f, 5.0f, 100.0f, "%.0f%%",
                "Gunfire (yours, near and distant), explosions, impacts and vehicles. 100% is the game's own."},
               {"volume_ambient", "Ambient Volume", "Audio", 0.0f, 100.0f, 5.0f, 100.0f, "%.0f%%",
                "Background ambience: the long sounds of the surroundings the game streams from the disc, such as rain. "
                "100% is the "
                "game's own."},
               {"volume_voice", "Voice Volume", "Audio", 0.0f, 100.0f, 5.0f, 100.0f, "%.0f%%",
                "Your team's and the enemy's voices, the radio included. 100% is the game's own."},
               {"volume_music", "Music Volume", "Audio", 0.0f, 100.0f, 5.0f, 100.0f, "%.0f%%",
                "The menu and mission music. 100% is the game's own."},
               {"volume_reverb", "Reverb", "Audio", 0.0f, 100.0f, 5.0f, 100.0f, "%.0f%%",
                "The echo of the surroundings on every sound. 100% is the game's own."},
               // the console's language (Language, top of the file): the disc has text, voices and videos in each
               {"language", "Language", "General", 0.0f, 4.0f, 1.0f, 0.0f, nullptr,
                "The game's language: text, voices and videos. Takes effect the next start.", false, kLanguageNames},
               // camera_view.cpp: the game keeps split screen in first person
               {"split_third_person", "Third Person in Split Screen", "Camera", 0.0f, 1.0f, 1.0f, 0.0f, nullptr,
                "Every player in split screen starts in third person; First / Third Person switches the keyboard "
                "player's view. Off is the game's own: first person only.", true}},
    .language = Language,
    .sound_category = SoundCategory,
    .sound_level = SoundLevel,
    .movement_modes = true,               // movement.cpp: Run (the game's full stick) Hold or Toggle
    .input_devices = true,                // split screen: the overlay's Input Devices (Players 1-4)
    .sprint_name = "Run",
    .persistent_bodies = true,  // bodies.cpp: the game's 10 s / 60 s body hiding held back, the oldest past the count hidden
    .radial_menu_analog = -1,
    .radial_menu_analogs = 0x0F,          // A, B, X, Y held each open a menu picked with the D-pad (Inventory is B); the mouse points it
    .radial_tap_analogs = 0x0D,           // ... from the keyboard A, X, Y open only once held (a quicker tap: a short press); B (Inventory) at once
    .radial_hold_ms = {300, 0, 150, 150},  // A R Reload 300 ms (its tap reloads); X Vision, Y Command 150 (user, 2026-11-27)
    .radial_menu_dpad = true,             // ... and WASD still move, the view holds still
    .patch_file = PatchFile,              // prompts.cpp: "press START" prompts say ENTER
    .patch_wants = PatchWants,            // ... asked first, so only that file is read whole
    .load = nullptr,                      // reads more from the settings file's toml::table
    .save = nullptr,                      // writes more into it
    .init = BloodInit,                    // blood.cpp: Summit Strike's blood files from its disc, before boot
    .loaded = nullptr,                    // image in memory, before its entry point runs
    .window = nullptr,                    // the game window is up
    .message = nullptr,                   // window messages first; true takes one
    .ui = MenuMouseUi,                    // menu_mouse.cpp: the main menu's arrows clicked, scroll icons
    .pad = MovementPad,                   // movement.cpp: Walk / Run / Slow Walk on the keys, the name wheel's cursor
    .rumble = nullptr,                    // changes a rumble before it is set
    .texture_swap = KeyIconSwap,          // key_icons.cpp: split screen, the keyboard's icons on its player's prompts only
    .issues = L"https://github.com/PepperBelly01/GR2-XBERecomp/issues/new",  // opened after a bug report (F10, a crash)
};

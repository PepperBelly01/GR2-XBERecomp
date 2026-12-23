# Tom Clancy's Ghost Recon 2 and Ghost Recon 2: Summit Strike - XBE Recomp

An unofficial native PC port of the original Xbox versions of Tom Clancy's Ghost Recon 2 and its follow-up, Ghost Recon 2: Summit Strike, with extended graphics options and other enhancements. Both games are started from one launcher and share their settings.

This port was created using the [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp) tool.

<a href="https://recomplauncher.com/game/gr2-xberecomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

> [!NOTE]
> This project does not include any game assets. You must provide the files from your own legally acquired copies of the games to install or build.

## Installation

- Put your game files in the `assets` folder: a disc image (.iso) of each game, or each game's extracted data files in a folder of its own. You can add one game or both.
- Run `GR2Launcher.exe` and pick a game. The first start of each game compiles its code for your PC, this only happens once.
- Recomp settings can be adjusted in the Settings overlay while the game is running, opened with <kbd>F10</kbd>. Both games share them, saved in `settings.toml` beside the launcher.
- Found a bug? Open the Settings overlay (<kbd>F10</kbd>) and click **Bug Report**: it puts a zip with the game's logs, settings and newest crash dump on your Desktop (your Windows user name is taken out of the logs) and opens the project's GitHub issue page. Attach the zip there and say what happened. After a crash, the game offers to make the report itself.
- **Quit Game** in the Settings overlay closes the game (click it twice to confirm).
- Ghost Recon 2 shows its blood effects when the Summit Strike disc is in `assets` too (the **Blood** option).

### Command line

- `GR2Launcher.exe --play gr2 --game="D:\Games\Ghost Recon 2.iso"` starts a game without the launcher's window, from a copy anywhere on your PC (`summitstrike` for Summit Strike). Without `--game` it uses the `assets` folder.
- `GR2Launcher.exe --prepare --gr2="<copy>" --summitstrike="<copy>"` compiles the games' code ahead, without a window. Give one copy or both. With both, Ghost Recon 2 takes its blood effects from that Summit Strike copy.
- With RecompLauncher, everything the games write goes in the `recompdata` folder: saves in `<Game>\hdd`, logs in `logs`, the compiled code in `<Game>`, and `settings.toml`.

## Features

### Display
- **Display Mode** - Switch between Fullscreen, Borderless and Windowed.
- **Resolution** - Lists every mode your monitor reports, replacing the original 640x480.
- **Render Resolution** - Renders the game at a percentage of the output resolution, for supersampling or downscaling.
- **Aspect Ratio** - 4:3 as on the Xbox, or 16:9, 16:10, 21:9 and 32:9, which show more to the sides while menus and the HUD's screens stay 4:3 in the middle. A shape other than the monitor's is shown with black bars.
- **HUD Width** - On a wide aspect ratio, the HUD sits at the screen's edges, or within 16:9 on ultrawide.
- **Max Frame Rate** - Play beyond the Xbox's 30 FPS, up to unlimited.
- **V-Sync** - Reduces screen tearing.
- **FPS Counter** - Displays the frame rate on screen.
- **Hide HUD** - Hides the HUD in play, for screenshots. <kbd>H</kbd> (Toggle HUD, rebindable) switches it in play.
- **Pause On Focus Loss** - The game and its sound pause while the window is in the background.

### Graphics
- **Multisample Antialiasing (MSAA)** - Smooths the edges of 3D shapes while keeping the image sharp.
- **Anisotropic Filtering** - Forces the selected anisotropic filtering level on all textures.
- **Ambient Occlusion** - Adds soft contact shadows where surfaces meet, with adjustable strength. It fades with the fog and stays under smoke.
- **Level of Detail** - Trees, buildings and objects keep their full detail 1x (the game's own) up to 8x further out.
- **Grass Distance** - Grass reaches 1x (the game's own) up to 8x further before it fades out, and fades into the fog like the ground around it.
- **Grass AO Distance** - How far out the grass takes ambient occlusion, 1x (10 m) up to 8x.
- **Shadow Distance** - Shadows of vehicles, objects and soldiers reach 1x (the game's own) up to 8x further before they fade.

### Camera
- **First / Third Person** - <kbd>P</kbd> switches between the first person and over the shoulder views.
- **Swap Shoulder** - <kbd>V</kbd> moves the third person camera to the other shoulder.
- **Camera Height**, **Camera Distance** and **Shoulder Offsets** - Place the third person camera higher, lower, closer, further back or further out to the side.

### Audio
- **Output** - Automatic, Stereo, 5.1 Surround or Mono. 3D sounds, the reverb and the surround channels are played as on the console.
- **Volume** - Separate Effects, Ambient, Voice and Music volumes, and the Reverb level, from 0 to 100%.

### General
- **Language** - English, French, German, Italian or Spanish: the text, voices and videos, from your own disc. Takes effect the next start.
- **Skip Intros** - Skips the logo movies at start up.
- **Blood** (Ghost Recon 2) - Adds the blood effects Summit Strike has, read from your Summit Strike disc.
- **Persistent Bodies** - Keeps the bodies of fallen soldiers on the map instead of clearing them after a few seconds.

### Mouse and Keyboard
- **Mouse Look** - Raw mouse input that turns the view directly, with separate horizontal and vertical sensitivity, inverted axes and a zoom sensitivity.
- **Rebindable Keys** - Two keys or mouse buttons per action. Button prompts in the menus and in play, and the hints and training texts, name the keys you have bound.
- **Movement** - Run (<kbd>Shift</kbd>) and Slow Walk (<kbd>Space</kbd>) beside the normal walk, Run as Hold or Toggle.
- **Weapon Keys** - <kbd>1</kbd> to <kbd>4</kbd> take out the primary weapon, secondary weapon, explosives and equipment at once, without the Inventory menu (still on the middle mouse button).
- **Hold Menus** - Reload, Vision and Command open their menus when held, and the mouse points at the choice.
- **Clickable Menus** - The menus, Equipment Setup and the profile name entry work with the mouse and keyboard. A left click skips a mission's opening cutscene.
- **Menu Keys** - <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> or the arrow keys move through the menus, <kbd>Q</kbd> and <kbd>E</kbd> turn the pages, and the page tabs show them.

### Controller
Supports Xbox, PlayStation and Switch controllers, with hot plugging and rumble. The controller plays as on the original Xbox.

### Split Screen
- **Third Person in Split Screen** - Gives every player the over the shoulder view, where the original games only allow first person. Off by default, in the overlay's camera settings; <kbd>P</kbd> switches the keyboard player's view on its own.
- **Input Devices** - Choose each player's devices (Players 1 to 4) in the Controller tab: a controller, the keyboard and mouse, or both. The keyboard and mouse can be given to any player.
- **Wide split views** - Two, three and four player views widen to the chosen aspect ratio instead of stretching.
- **Per player prompts** - Button prompts show the keys for the keyboard player and the controller's buttons for everyone else, the pause menu following whoever opened it.
- **Mouse look** - The mouse turns only the keyboard player's soldier.
- **Loadout** - The keyboard player's loadout before a co-op mission works with the keyboard and mouse in their part of the screen.

### Miscellaneous
- **Launcher** - `GR2Launcher.exe` starts either game and remembers the last one picked. Its Language box (bottom left) sets the language for both games, and it tells you when a newer version is out on GitHub.
- **Saves** - Each profile keeps its own mid-mission saves. Deleting a profile deletes its saves.

## Known Issues

- Enemies that respawn reuse the soldiers already killed, so those bodies still disappear when they come back.

## System Requirements

### Minimum
- **OS**
  - Windows 10 64-bit
- **GPU** with support for Direct3D 12

## Credits

- [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp), the recompiler and runtime this is built on.
- [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) for the overridable function layout and instruction hooks.
- [Zydis](https://github.com/zyantific/zydis) for decoding x86 instructions, [toml++](https://github.com/marzer/tomlplusplus) for the configs, [Dear ImGui](https://github.com/ocornut/imgui) for the settings overlay and [SDL](https://github.com/libsdl-org/SDL) for the window, input and controllers.

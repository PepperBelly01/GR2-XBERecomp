# Tom Clancy's Ghost Recon 2: Summit Strike - XBE Recomp

An unofficial native PC port of the original Xbox version of Tom Clancy's Ghost Recon 2: Summit Strike, with extended graphics options and other enhancements.

This port was created using the [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp) tool.

> [!NOTE]
> This project does not include any game assets. You must provide the files from your own legally acquired copy of the game to install or build.

## Installation

- Put your game files in the `assets` folder. This can be an ISO, or the extracted data files.
- Run `SummitStrike.exe`. The first start compiles the game's code for your PC, this only happens once.
- Recomp settings can be adjusted in the Settings overlay while the game is running, opened with <kbd>F10</kbd>. They are saved in `settings.toml` beside the exe.
- Found a bug? Open the Settings overlay (<kbd>F10</kbd>) and click **Bug Report**: it puts a zip with the game's logs, settings and newest crash dump on your Desktop (your Windows user name is taken out of the logs) and opens the project's GitHub issue page. Attach the zip there and say what happened. After a crash, the game offers to make the report itself.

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

### Camera
- **First / Third Person** - <kbd>P</kbd> switches between the first person and over the shoulder views.
- **Swap Shoulder** - <kbd>V</kbd> moves the third person camera to the other shoulder.
- **Camera Height**, **Camera Distance** and **Shoulder Offsets** - Place the third person camera higher, lower, closer, further back or further out to the side.

### Audio
- **Output** - Automatic, Stereo, 5.1 Surround or Mono. 3D sounds, the reverb and the surround channels are played as on the console.

### General
- **Skip Intros** - Skips the logo movies at start up.
- **Persistent Bodies** - Keeps the bodies of fallen soldiers on the map instead of clearing them after a few seconds.

### Mouse and Keyboard
- **Mouse Look** - Raw mouse input that turns the view directly, with separate horizontal and vertical sensitivity, inverted axes and a zoom sensitivity.
- **Rebindable Keys** - Two keys or mouse buttons per action. Button prompts in the menus and in play show the keys you have bound.
- **Movement** - Run (<kbd>Shift</kbd>) and Slow Walk (<kbd>Space</kbd>) beside the normal walk, Run as Hold or Toggle.
- **Hold Menus** - Reload, Vision and Command open their menus when held, and the mouse points at the choice.
- **Clickable Menus** - The menus, Equipment Setup and the profile name entry work with the mouse and keyboard. A left click skips a mission's opening cutscene.

### Controller
Supports Xbox, PlayStation and Switch controllers, with hot plugging and rumble. The controller plays as on the original Xbox.

### Split Screen
- **Input Devices** - Choose each player's devices (Players 1 to 4) in the Controller tab: a controller, the keyboard and mouse, or both. The keyboard and mouse can be given to any player.
- **Wide split views** - Two, three and four player views widen to the chosen aspect ratio instead of stretching.
- **Per player prompts** - Button prompts show the keys for the keyboard player and the controller's buttons for everyone else, the pause menu following whoever opened it.
- **Mouse look** - The mouse turns only the keyboard player's soldier.
- **Loadout** - The keyboard player's loadout before a co-op mission works with the keyboard and mouse in their part of the screen.

### Miscellaneous
- **Boot Splash** - Place a `splash.png` (or `.bmp`) beside the exe to display a splash screen at launch.

## Known Issues

- Enemies that respawn reuse the soldiers already killed, so those bodies still disappear when they come back.

## System Requirements

### Minimum
- **OS**
  - Windows 10 64-bit
- **GPU** with support for Direct3D 12

## Building

### 1. Clone the Repository
Clone this repository using [Git](https://git-scm.com/).

### 2. Add the Required Game Files
Place your extracted game data files in the `assets` folder. `default.xbe` must be there, with the game's folders beside it.

### 3. Install Dependencies
Install Visual Studio 2022 with **Desktop development with C++**, **C++ Clang tools for Windows** and **C++ CMake tools for Windows** (`build.bat` offers to add the last two).

### 4. Build the Project
Run `build.bat`. The first build recompiles the game and takes a while. The exe is written to `out\build\release`.

## Credits

- [Xbox XBE Recomp](https://github.com/TGP482/XboxXBE-Recomp), the recompiler and runtime this is built on.
- [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) for the overridable function layout and instruction hooks.
- [Zydis](https://github.com/zyantific/zydis) for decoding x86 instructions, [toml++](https://github.com/marzer/tomlplusplus) for the configs, [Dear ImGui](https://github.com/ocornut/imgui) for the settings overlay and [SDL](https://github.com/libsdl-org/SDL) for the window, input and controllers.

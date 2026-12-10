# GB Emulator
 
A Game Boy emulator written in C++17. It uses SDL3 for window, input and audio, and SDL3_ttf for text rendering. Both libraries are included as Git submodules and are built from source, so there is nothing to download separately.
 
## Requirements
 
- Git
- CMake 3.21 or newer
- A C++17 compiler
  - **Windows:** Visual Studio or "Build Tools for Visual Studio" with the "Desktop development with C++" workload
  - **macOS:** Xcode command line tools (`xcode-select --install`)
  - **Linux:** `sudo apt install build-essential cmake git`, plus the SDL3 build dependencies:
    ```
    sudo apt install libx11-dev libxext-dev libwayland-dev libxkbcommon-dev \
      libasound2-dev libpulse-dev libgl1-mesa-dev
    ```
- A Game Boy ROM file (`.gb`). ROMs are not included, so use one you legally own.
 
## 1. Get the code
 
Clone with submodules:
 
```
git clone --recurse-submodules https://github.com/heirocynical/GBA_emulator.git
cd GBA_emulator
```
 
If you already cloned without `--recurse-submodules`, run this from the project folder:
 
```
git submodule update --init --recursive
```
 
The `--recursive` part is required. SDL_ttf has its own nested submodules, and the build fails without them.
 
## 2. Build
 
From the project root:
 
```
cmake -B build
cmake --build build --config Release
```
 
The first build takes several minutes because SDL3 and SDL3_ttf are compiled from source. Later builds are much faster.
 
To build only the emulator core library without the desktop app:
 
```
cmake -B build -DBUILD_DESKTOP=OFF
```
 
## 3. Run
 
The desktop executable is `gbemu` (`gbemu.exe` on Windows). The build puts it directly in the `build/` folder. With Visual Studio it ends up in `build/Release/`.
 
Run it from a terminal and pass a ROM with `--rom`:
 
```
./build/gbemu --rom path/to/game.gb
```
 
On Windows:
 
```
build\Release\gbemu.exe --rom path\to\game.gb
```
 
### Arguments
 
| Argument | Description |
|----------|-------------|
| `--rom <file>`, `-r <file>` | **Required.** Path to the `.gb` ROM to run. |
| `--bootrom <file>`, `-b <file>` | Use this boot ROM file instead of the built-in one. |
| `--no-bootrom` | Skip the boot ROM and start the game directly. Takes priority over `--bootrom`. |
| `--load-save <file>`, `-l <file>` | Load cartridge save RAM from this `.sav` file. It must belong to the same game. |
| `--sound` | Enable audio. Audio is off by default. |
| `--debug` | Show the debug view (tile map, sprites, background map, registers) and enable the pause (`P`) and step (`N`) keys. |
 
Arguments can be given in any order. The program exits with an error message if a file passed to `--rom`, `--bootrom` or `--load-save` does not exist.
 
`--debug` loads its font from `fonts/VT323-Regular.ttf` relative to the folder you run from, so start the emulator from the project root. Without the font the debug text won't be drawn.
 
Examples:
 
```
./build/gbemu --rom roms/game.gb --sound
./build/gbemu -r roms/game.gb -l saves/GAME.sav --debug
./build/gbemu --rom roms/game.gb --no-bootrom
```
 
## Controls
 
### Game Boy buttons
 
| Key | Game Boy button |
|-----|-----------------|
| Arrow keys | D-pad (Up / Down / Left / Right) |
| `Z` | A |
| `X` | B |
| `Space` | Start |
| `Enter` | Select |
 
### Emulator keys
 
| Key | Action |
|-----|--------|
| `Esc` | Open or close the menu (the game pauses while it is open) |
| `S` | Save the cartridge RAM to `saves/<title>.sav` (same as **Save game** in the menu) |
| `M` | Mute or unmute sound (only has an effect when started with `--sound`) |
| `C` | Cycle the color mode: Normal, Retro, Gray |
| `P` | Pause or resume (`--debug` only) |
| `N` | Step one instruction while paused (`--debug` only) |
 
### Menu
 
Press `Esc` to open the menu. It has these entries: Resume, Save game, Reload ROM, Sound, Color and Quit.
 
| Key | Action |
|-----|--------|
| `Up` / `Down` | Move the selection |
| `Left` / `Right` | Change the value on the Sound and Color rows |
| `Enter` or `Z` | Select the highlighted entry |
| `Esc` or `X` | Close the menu |
 
While the menu is open the game does not receive any input.
 
## Troubleshooting
 
- **"SDL3.dll was not found" (Windows):** SDL is built as a shared library. Copy `SDL3.dll` from the build folder into the same folder as the executable.
- **Errors about missing files in `external/`:** the submodules were not fetched. Run `git submodule update --init --recursive`.
- **Linux build fails with missing X11 / Wayland / audio headers:** install the packages listed under Requirements.
- **CMake version error:** this project needs CMake 3.21 or newer. Check with `cmake --version`.
- **Rebuilding from scratch:** delete the `build/` folder and repeat step 2.
 
## Project layout
 
| Path | Purpose |
|------|---------|
| `src/` | Emulator core source files, built into the `GBCore` library |
| `include_files/` | Header files for the core |
| `run_desktop/` | Desktop application (window, input, main loop) |
| `bootrom/` | Boot ROM source (uses `hardware.inc` from the gbdev project) |
| `external/` | SDL3 and SDL3_ttf (Git submodules) |
 

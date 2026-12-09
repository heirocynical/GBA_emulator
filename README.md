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

The desktop executable is built from the `run_desktop/` folder, so look for it under `build/run_desktop/`.

- **Windows:** `build\run_desktop\Release\` (or `build\run_desktop\`)
- **macOS / Linux:** `build/run_desktop/`

Run it from a terminal, passing the path to a ROM:

```
./build/run_desktop/<executable-name> path/to/game.gb
```

Replace `<executable-name>` with the actual file name in that folder. See `run_desktop/CMakeLists.txt` for the target name.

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

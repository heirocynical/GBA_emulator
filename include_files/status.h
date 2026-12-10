#pragma once

#include <string>

enum ColorModes { NORMAL = 0, RETRO = 1, GRAY = 2 };

// Number of entries in the in-game menu (see Joypad::run_menu_item and Renderer::draw_menu)
constexpr int MENU_ITEM_COUNT = 7;

struct Status {
    bool debug = false;

    bool isRunning = false;
    bool isPaused = false;
    bool doStep = false;
    bool soundEnabled = true;
    bool audioAvailable = false;  // true only when the emulator was started with --sound

    int colorMode = NORMAL;

    // In-game menu
    bool menuOpen = false;
    bool menuWasPaused = false;  // pause state to restore when the menu closes
    int menuIndex = 0;

    // Asks GB::run_step to reset the console (keeps cartridge save RAM)
    bool requestReset = false;

    // Short on-screen message ("Game saved", ...), shown for messageFrames frames
    std::string message;
    int messageFrames = 0;
};

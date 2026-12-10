#pragma once

#include <string>

enum ColorModes { NORMAL = 0, RETRO = 1, GRAY = 2 };

// Things the in-game menu asks the emulator to do
enum MenuAction { MENU_NONE = 0, MENU_SAVE, MENU_RELOAD, MENU_QUIT };

struct Status {
    bool debug = false;

    bool isRunning = false;
    bool isPaused = false;
    bool doStep = false;
    bool soundEnabled = true;
    bool soundAvailable = false;  // true when an audio device was opened (--sound)

    int colorMode = NORMAL;

    // In-game menu
    bool menuOpen = false;
    int menuIndex = 0;
    MenuAction pendingAction = MENU_NONE;
    std::string menuMessage;
    int menuMessageFrames = 0;
};

#include "menu.h"

#include <string>

namespace {

enum Item { ITEM_RESUME, ITEM_SAVE, ITEM_RELOAD, ITEM_SOUND, ITEM_COLOUR, ITEM_QUIT, ITEM_COUNT };

const char *colour_names[] = {"NORMAL", "RETRO", "GRAY"};

std::string label(const Status &status, int item) {
    switch (item) {
        case ITEM_RESUME:
            return "Resume";
        case ITEM_SAVE:
            return "Save game";
        case ITEM_RELOAD:
            return "Reload ROM";
        case ITEM_SOUND:
            if (!status.soundAvailable)
                return "Sound: N/A";
            return std::string("Sound: ") + (status.soundEnabled ? "ON" : "OFF");
        case ITEM_COLOUR:
            return std::string("Colour: ") + colour_names[status.colorMode % 3];
    }
    return "Quit";
}

// Left / Right (or Enter) on the Sound and Colour rows
void change_value(Status &status, int item, int direction) {
    if (item == ITEM_SOUND && status.soundAvailable)
        status.soundEnabled = !status.soundEnabled;
    else if (item == ITEM_COLOUR)
        status.colorMode = (status.colorMode + 3 + direction) % 3;
}

}  // namespace

void menu_toggle(Status &status) {
    status.menuOpen = !status.menuOpen;
    status.menuIndex = 0;
    status.menuMessageFrames = 0;
}

void menu_handle_key(Status &status, SDL_Keycode key, bool repeat) {
    switch (key) {
        case SDLK_UP:
            status.menuIndex = (status.menuIndex + ITEM_COUNT - 1) % ITEM_COUNT;
            break;
        case SDLK_DOWN:
            status.menuIndex = (status.menuIndex + 1) % ITEM_COUNT;
            break;
        case SDLK_LEFT:
            change_value(status, status.menuIndex, -1);
            break;
        case SDLK_RIGHT:
            change_value(status, status.menuIndex, +1);
            break;
        case SDLK_RETURN:
        case SDLK_Z:
            if (repeat)
                break;
            switch (status.menuIndex) {
                case ITEM_RESUME:
                    status.menuOpen = false;
                    break;
                case ITEM_SAVE:
                    status.pendingAction = MENU_SAVE;
                    break;
                case ITEM_RELOAD:
                    status.pendingAction = MENU_RELOAD;
                    break;
                case ITEM_QUIT:
                    status.pendingAction = MENU_QUIT;
                    break;
                default:
                    change_value(status, status.menuIndex, +1);
                    break;
            }
            break;
        case SDLK_X:
            status.menuOpen = false;
            break;
    }
}

void menu_draw(SDL_Renderer *renderer, Status &status, const SDL_FRect &area) {
    // Dim the game underneath
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 180);
    SDL_RenderFillRect(renderer, &area);

    // Debug text is 8x8 pixels per character, so a 160x144 viewport fits 20 columns
    const float x = area.x + 16;
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDebugText(renderer, area.x + 48, area.y + 8, "- MENU -");

    for (int i = 0; i < ITEM_COUNT; i++) {
        bool selected = (i == status.menuIndex);
        if (selected)
            SDL_SetRenderDrawColor(renderer, 255, 230, 0, 255);
        else
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);

        std::string line = std::string(selected ? "> " : "  ") + label(status, i);
        SDL_RenderDebugText(renderer, x - 8, area.y + 28 + i * 12, line.c_str());
    }

    if (status.menuMessageFrames > 0) {
        SDL_SetRenderDrawColor(renderer, 120, 255, 120, 255);
        SDL_RenderDebugText(renderer, x, area.y + 112, status.menuMessage.c_str());
        status.menuMessageFrames--;
    }

    SDL_SetRenderDrawColor(renderer, 160, 160, 160, 255);
    SDL_RenderDebugText(renderer, area.x + 8, area.y + 130, "Enter ok  Esc back");

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
}

#pragma once

#include <SDL3/SDL.h>

#include "status.h"

// Simple in-game menu: Resume / Save / Reload / Sound / Colour / Quit.
// All of its state lives in Status, so Joypad (input), Renderer (drawing)
// and GB (actions) can share it without owning a Menu object.

// Open the menu if it is closed, close it if it is open.
void menu_toggle(Status &status);

// Feed a key press to the menu. Only call this while status.menuOpen is true.
// Save / Reload / Quit are not done here, they are requested through
// status.pendingAction and carried out by GB::handle_menu_action().
void menu_handle_key(Status &status, SDL_Keycode key, bool repeat);

// Draw the menu on top of `area` (the game viewport).
void menu_draw(SDL_Renderer *renderer, Status &status, const SDL_FRect &area);

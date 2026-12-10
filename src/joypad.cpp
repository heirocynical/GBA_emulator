#include "joypad.h"

Joypad::Joypad(Status* status, Interrupts* interrupts, MMU* mmu) {
    this->interrupts = interrupts;
    this->mmu = mmu;
    this->status = status;
}

void Joypad::key_press(ButtonFlags key) { this->joypad_state = mmu->joypad & ~(0xFF & key); }

void Joypad::key_release(ButtonFlags key) { this->joypad_state = mmu->joypad | (0xFF & key); }
void Joypad::update_joypad_memory() {
    if (this->joypad_state) {
        mmu->joypad = this->joypad_state;
        this->joypad_state = 0;
        interrupts->set_interrupt_flag(INTERRUPT_JOYPAD);
    }
}

// ---------------------------------------------------------------------------
// In-game menu (opened with Esc)
// ---------------------------------------------------------------------------

void Joypad::show_message(const std::string& text) {
    status->message = text;
    status->messageFrames = 150;  // about 2.5 seconds
}

void Joypad::open_menu() {
    status->menuWasPaused = status->isPaused;
    status->isPaused = true;  // the emulation stops while the menu is open
    status->menuOpen = true;
    status->menuIndex = 0;
}

void Joypad::close_menu() {
    status->menuOpen = false;
    status->isPaused = status->menuWasPaused;
}

void Joypad::handle_menu_key(SDL_Keycode key) {
    switch (key) {
        case SDLK_UP:
            status->menuIndex = (status->menuIndex + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
            break;
        case SDLK_DOWN:
            status->menuIndex = (status->menuIndex + 1) % MENU_ITEM_COUNT;
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_SPACE:
        case SDLK_Z:
            run_menu_item(status->menuIndex);
            break;
        case SDLK_X:
            close_menu();
            break;
        default:
            break;
    }
}

// Keep the item order in sync with Renderer::draw_menu
void Joypad::run_menu_item(int index) {
    Cartridge* cartridge = mmu->cartridge;

    switch (index) {
        case 0:  // Resume
            close_menu();
            break;

        case 1:  // Save game
            if (cartridge->ram_size() == 0)
                show_message("No save RAM in game");
            else if (cartridge->write_save_state())
                show_message("Game saved");
            else
                show_message("Save failed");
            break;

        case 2: {  // Load last save, then restart so the game sees the loaded data
            std::string file = cartridge->latest_save_file();
            if (file.empty()) {
                show_message("No save found");
            } else if (cartridge->load_save_state(file)) {
                status->requestReset = true;
                close_menu();
                show_message("Save loaded");
            } else {
                show_message("Load failed");
            }
            break;
        }

        case 3:  // Restart game (save RAM is kept, like pressing reset on a real console)
            status->requestReset = true;
            close_menu();
            show_message("Game restarted");
            break;

        case 4:  // Sound on/off
            if (status->audioAvailable)
                status->soundEnabled = !status->soundEnabled;
            else
                show_message("Run with --sound");
            break;

        case 5:  // Color mode
            status->colorMode = (1 + status->colorMode) % 3;
            break;

        case 6:  // Quit
            status->isRunning = false;
            break;
    }
}

// ---------------------------------------------------------------------------

void Joypad::check(int last_instr_cycles) {
    joypad_cycles += last_instr_cycles;
    if (!status->isPaused) {
        if (joypad_cycles < 65536)
            return;
        joypad_cycles -= 65536;
    }

    SDL_Event event;
    while (SDL_PollEvent(&event)){
    switch (event.type) {
        case SDL_EVENT_KEY_UP:
            switch (event.key.key) {
                // Releasing keys always works, so no button gets stuck if the menu opens while it is held
                case SDLK_RIGHT:
                    key_release(JOYPAD_RIGHT);
                    break;
                case SDLK_LEFT:
                    key_release(JOYPAD_LEFT);
                    break;
                case SDLK_UP:
                    key_release(JOYPAD_UP);
                    break;
                case SDLK_DOWN:
                    key_release(JOYPAD_DOWN);
                    break;
                case SDLK_Z:
                    key_release(JOYPAD_A);
                    break;
                case SDLK_X:
                    key_release(JOYPAD_B);
                    break;
                case SDLK_SPACE:
                    key_release(JOYPAD_START);
                    break;
                case SDLK_RETURN:
                    key_release(JOYPAD_SELECT);
                    break;
                // Shortcut keys are ignored while the menu is open
                case SDLK_C:
                    if (!status->menuOpen)
                        status->colorMode = (1 + status->colorMode) % 3;
                    break;
                case SDLK_P:
                    if (status->debug && !status->menuOpen)
                        status->isPaused = !status->isPaused;
                    break;
                case SDLK_S:
                    if (!status->menuOpen)
                        mmu->save_game_state();
                    break;
                case SDLK_N:
                    if (status->debug && !status->menuOpen)
                        status->doStep = true;
                    break;
                case SDLK_M:
                    if (!status->menuOpen)
                        status->soundEnabled = !status->soundEnabled;
                    break;
            }
            break;
        case SDL_EVENT_KEY_DOWN:
            // Esc opens and closes the menu
            if (event.key.key == SDLK_ESCAPE) {
                if (!event.key.repeat) {
                    if (status->menuOpen)
                        close_menu();
                    else
                        open_menu();
                }
                break;
            }

            // While the menu is open the keys control the menu, not the game
            if (status->menuOpen) {
                handle_menu_key(event.key.key);
                break;
            }

            switch (event.key.key) {
                case SDLK_RIGHT:
                    key_press(JOYPAD_RIGHT);
                    break;
                case SDLK_LEFT:
                    key_press(JOYPAD_LEFT);
                    break;
                case SDLK_UP:
                    key_press(JOYPAD_UP);
                    break;
                case SDLK_DOWN:
                    key_press(JOYPAD_DOWN);
                    break;
                case SDLK_Z:
                    key_press(JOYPAD_A);
                    break;
                case SDLK_X:
                    key_press(JOYPAD_B);
                    break;
                case SDLK_SPACE:
                    key_press(JOYPAD_START);
                    break;
                case SDLK_RETURN:
                    key_press(JOYPAD_SELECT);
                    break;
            }
            break;
        case SDL_EVENT_QUIT:
            this->status->isRunning = false;
            exit(0);
            break;
    }
    }
    update_joypad_memory();
}

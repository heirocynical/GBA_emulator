#include "renderer.h"

Renderer::Renderer(Status *status, CPU *cpu, PPU *gpu, Registers *registers, Interrupts *interrupts, MMU *mmu) {
    this->cpu = cpu;
    this->ppu = gpu;
    this->registers = registers;
    this->mmu = mmu;
    this->interrupts = interrupts;
    this->status = status;
}

void Renderer::init() {
    viewport_pixels.fill(0xFF);

    this->init_window(this->window_width, this->window_height);

    this->viewport_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                               this->viewport_width, this->viewport_height);
}

void Renderer::init_window(float window_width, float window_height) {
    SDL_Init(SDL_INIT_VIDEO);

    // Draw everything 2x bigger when the screen has room for it. The debug view is 464x400, which at 2x
    // is bigger than many laptop screens, so fall back to 1x there instead of getting a cut-off window.
    int scale = 2;
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable) && usable.w > 0 && usable.h > 0) {
        while (scale > 1 && (window_width * scale > usable.w - 40 || window_height * scale > usable.h - 100))
            scale--;
    }

    SDL_CreateWindowAndRenderer("NoobBoy", window_width * scale, window_height * scale, 0, &this->window,
                                &this->renderer);
    SDL_SetRenderLogicalPresentation(this->renderer, window_width, window_height,
                                     SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    SDL_SetWindowResizable(this->window, false);

    SDL_SetWindowTitle(this->window, mmu->cartridge->rom_title.c_str());
}

void Renderer::check_framerate() {
    using clock = std::chrono::steady_clock;
    const auto frame = std::chrono::microseconds(framerate_time_us);
    const auto now = clock::now();

    // Schedule every frame against an absolute deadline. A sleep that wakes up late then only
    // shortens the next sleep, so the average stays at exactly 59.73 fps. (Sleeping for
    // "frame time minus time taken" and restarting the clock afterwards loses the lateness of
    // every sleep, about 1 ms per frame on Windows. The sound card keeps its own clock, so it
    // then runs out of samples, and that is the crackling.)
    if (next_frame_time == clock::time_point{} || now - next_frame_time > std::chrono::milliseconds(100))
        next_frame_time = now;  // first frame, or after a pause / window drag: start over
    next_frame_time += frame;

    // Sleep for most of the wait, then spin for the last bit: sleeps are only ~1 ms accurate
    const auto margin = std::chrono::microseconds(1500);
    if (next_frame_time - now > margin)
        std::this_thread::sleep_for(next_frame_time - now - margin);
    while (clock::now() < next_frame_time)
        std::this_thread::yield();
}

void Renderer::render() {
    this->check_framerate();

    switch (this->status->colorMode) {
        case NORMAL:
            SDL_SetTextureColorMod(viewport_texture, 255, 255, 255);
            break;
        case RETRO:
            SDL_SetTextureColorMod(viewport_texture, 155, 188, 15);
            break;
        case GRAY:
            SDL_SetTextureColorMod(viewport_texture, 224, 219, 205);
            break;
    }

    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderClear(renderer);
    SDL_SetRenderTarget(renderer, viewport_texture);

    draw();

    SDL_RenderTexture(renderer, viewport_texture, NULL, &this->viewport_rect);

    draw_menu();
    if (status->messageFrames > 0)
        status->messageFrames--;

    SDL_RenderPresent(renderer);
}

// Menu text uses SDL's built-in 8x8 debug font, so no font file is needed.
// The game screen is 160 pixels wide, so lines can be at most 20 characters long.
void Renderer::draw_menu() {
    const bool show_message = status->messageFrames > 0;
    if (!status->menuOpen && !show_message)
        return;

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    if (status->menuOpen) {
        // Darken the game screen
        SDL_FRect shade = {0, 0, (float)viewport_width, (float)viewport_height};
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 200);
        SDL_RenderFillRect(renderer, &shade);

        const char *colour_names[] = {"Normal", "Retro", "Gray"};
        std::string sound_label = !status->audioAvailable ? "Sound: n/a"
                                  : status->soundEnabled  ? "Sound: On"
                                                          : "Sound: Off";

        // Keep this order in sync with Joypad::run_menu_item
        std::string items[MENU_ITEM_COUNT] = {"Resume",
                                              "Save game",
                                              "Load last save",
                                              "Restart game",
                                              sound_label,
                                              std::string("Colors: ") + colour_names[status->colorMode % 3],
                                              "Quit"};

        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDebugText(renderer, 40, 6, "== MENU ==");
        for (int i = 0; i < MENU_ITEM_COUNT; i++) {
            std::string line = (i == status->menuIndex ? "> " : "  ") + items[i];
            SDL_RenderDebugText(renderer, 8, 24 + i * 12, line.c_str());
        }

        SDL_SetRenderDrawColor(renderer, 150, 150, 150, 255);
        SDL_RenderDebugText(renderer, 8, 110, "Up/Down Enter  Esc");
    }

    if (show_message) {
        // Message strip along the bottom of the screen
        SDL_FRect strip = {0, (float)viewport_height - 20, (float)viewport_width, 20};
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 200);
        SDL_RenderFillRect(renderer, &strip);

        SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);
        SDL_RenderDebugText(renderer, 8, (float)viewport_height - 15, status->message.c_str());
    }
}

void Renderer::draw() { draw_viewport(); }

void Renderer::draw_viewport() {
    for (int i = 0; i < 144 * 160; i++) {
        Colour colour = ppu->framebuffer[i];
        std::copy(colour.colours, colour.colours + 4, viewport_pixels.begin() + i * 4);
    }
    SDL_UpdateTexture(viewport_texture, NULL, viewport_pixels.data(), this->viewport_width * 4);
}
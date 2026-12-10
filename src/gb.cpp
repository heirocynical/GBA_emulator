#include "gb.h"
#include "menu.h"

void GB::init(std::string rom, bool no_bootrom, std::string bootrom, std::string save_file, bool debug, bool sound,
              bool headless) {
    Cartridge *cartridge = new Cartridge(rom, save_file);
    this->init(cartridge, no_bootrom, bootrom, debug, sound, headless);
}

void GB::init(Cartridge *cartridge, bool no_bootrom, std::string bootrom, bool debug, bool sound, bool headless) {
    opts.no_bootrom = no_bootrom;
    opts.bootrom = bootrom;
    opts.debug = debug;
    opts.sound = sound;
    opts.headless = headless;

    status.debug = debug;
    status.soundAvailable = sound && !headless;

    build_core(cartridge);

    if (!headless) {
        if (debug)
            renderer = new DebugRenderer(&status, cpu, ppu, &registers, interrupts, mmu);
        else
            renderer = new Renderer(&status, cpu, ppu, &registers, interrupts, mmu);
        renderer->init();
    }

    status.isRunning = true;
}

// Creates everything except the window/renderer, which survives a reload
void GB::build_core(Cartridge *cart) {
    registers = Registers();

    cartridge = cart;
    mmu = new MMU(cartridge);

    interrupts = new Interrupts(&registers, mmu);
    timer = new Timer(interrupts);
    cpu = new CPU(&registers, interrupts, timer, mmu);
    ppu = new PPU(&registers, interrupts, mmu);
    mmu->timer = timer;
    apu = new APU(&status, mmu, !opts.sound || opts.headless);

    if (!opts.headless)
        joypad = new Joypad(&status, interrupts, mmu);

    if (opts.no_bootrom)
        cpu->no_bootrom_init();
    else if (!opts.bootrom.empty())
        mmu->load_boot_rom(opts.bootrom);
    else
        mmu->load_default_boot_rom();
}

void GB::destroy_core() {
    delete apu;  // first: closes the audio device so its thread stops reading the MMU
    delete joypad;
    delete cpu;
    delete ppu;
    delete timer;
    delete interrupts;
    delete mmu;
    delete cartridge;

    apu = nullptr;
    joypad = nullptr;
    cpu = nullptr;
    ppu = nullptr;
    timer = nullptr;
    interrupts = nullptr;
    mmu = nullptr;
    cartridge = nullptr;
}

void GB::reload() {
    std::string rom = cartridge->rom_path;
    std::string save = cartridge->save_path;

    destroy_core();
    build_core(new Cartridge(rom, save));

    // The window and renderer are kept, so point them at the new emulator objects
    if (renderer) {
        renderer->cpu = cpu;
        renderer->ppu = ppu;
        renderer->interrupts = interrupts;
        renderer->mmu = mmu;
    }
}

void GB::handle_menu_action() {
    MenuAction action = status.pendingAction;
    status.pendingAction = MENU_NONE;

    switch (action) {
        case MENU_SAVE:
            if (cartridge->ram_size == 0)
                status.menuMessage = "No save RAM";
            else
                status.menuMessage = cartridge->write_save_state() ? "Saved!" : "Save failed";
            status.menuMessageFrames = 120;
            break;
        case MENU_RELOAD:
            reload();
            status.menuOpen = false;
            break;
        case MENU_QUIT:
            status.isRunning = false;
            break;
        default:
            break;
    }
}

bool GB::run_step() {
    mmu->clock.t_instr = 0;

    // The menu pauses the game just like the debug pause does
    bool paused = status.isPaused || status.menuOpen;

    if (!paused || status.doStep) {
        bool interrupted = interrupts->check();
        if (!interrupted)
            cpu->step();
        ppu->step();
    }

    status.doStep = false;

    if (joypad)
        joypad->check(mmu->clock.t_instr);

    if (status.pendingAction != MENU_NONE)
        handle_menu_action();

    paused = status.isPaused || status.menuOpen;

    if (renderer && (ppu->can_render || paused)) {
        renderer->render();
        ppu->can_render = false;
        return true;
    }
    return false;
}

void GB::run() {
    while (status.isRunning) {
        this->run_step();
    }
}

void GB::run_until_next_frame() {
    while (!this->run_step()) {
    }
}

#include "gb.h"

#include <cstring>
#include <new>

void GB::init(std::string rom, bool no_bootrom, std::string bootrom, std::string save_file, bool debug, bool sound,
              bool headless) {
    Cartridge *cartridge = new Cartridge(rom, save_file);
    this->init(cartridge, no_bootrom, bootrom, debug, sound, headless);
}

void GB::init(Cartridge *cartridge, bool no_bootrom, std::string bootrom, bool debug, bool sound, bool headless) {
    this->cartridge = cartridge;
    mmu = new MMU(cartridge);

    interrupts = new Interrupts(&registers, mmu);
    timer = new Timer(interrupts);
    cpu = new CPU(&registers, interrupts, timer, mmu);
    ppu = new PPU(&registers, interrupts, mmu);
    mmu->timer = timer;
    apu = new APU(&status, mmu, !sound || headless);
    status.debug = debug;
    status.audioAvailable = sound && !headless;
    no_bootrom_option = no_bootrom;
    bootrom_option = bootrom;

    if (!headless) {
        joypad = new Joypad(&status, interrupts, mmu);

        if (debug)
            renderer = new DebugRenderer(&status, cpu, ppu, &registers, interrupts, mmu);
        else
            renderer = new Renderer(&status, cpu, ppu, &registers, interrupts, mmu);
        renderer->init();
    }

    if (no_bootrom)
        cpu->no_bootrom_init();
    else if (!bootrom.empty())
        mmu->load_boot_rom(bootrom);
    else
        mmu->load_default_boot_rom();

    status.isRunning = true;
}

// Resets the console like pressing the reset button: CPU, memory, graphics, timer and cartridge
// bank registers start over, but the cartridge's save RAM is kept. The components are rebuilt in
// place (same addresses), so every pointer the other classes hold stays valid.
void GB::reset() {
    if (cartridge->mbc)
        cartridge->mbc->reset();

    mmu->~MMU();
    new (mmu) MMU(cartridge);
    std::memset(mmu->memory, 0, sizeof(mmu->memory));

    registers.af = 0;
    registers.bc = 0;
    registers.de = 0;
    registers.hl = 0;
    registers.sp = 0;
    registers.pc = 0;

    interrupts->~Interrupts();
    new (interrupts) Interrupts(&registers, mmu);
    interrupts->set_master_flag(false);

    timer->~Timer();
    new (timer) Timer(interrupts);
    mmu->timer = timer;

    ppu->~PPU();
    new (ppu) PPU(&registers, interrupts, mmu);

    // Silence the sound channels
    apu->ch1.enabled = false;
    apu->ch2.enabled = false;
    apu->wave.enabled = false;
    apu->noise.enabled = false;

    if (no_bootrom_option)
        cpu->no_bootrom_init();
    else if (!bootrom_option.empty())
        mmu->load_boot_rom(bootrom_option);
    else
        mmu->load_default_boot_rom();
}

bool GB::run_step() {
    if (status.requestReset) {
        status.requestReset = false;
        reset();
    }

    mmu->clock.t_instr = 0;

    if (!status.isPaused || status.doStep) {
        bool interrupted = interrupts->check();
        if (!interrupted)
            cpu->step();
        ppu->step();
        if (apu)
            apu->step(mmu->clock.t_instr);
    }

    status.doStep = false;

    if (joypad)
        joypad->check(mmu->clock.t_instr);

    if (renderer && (ppu->can_render || status.isPaused)) {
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
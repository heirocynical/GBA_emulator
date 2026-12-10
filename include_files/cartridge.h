#pragma once

#include "mbc.h"

#include <string>
#include <iostream>
#include <fstream>
#include <cstring>
#include <filesystem>
#include <sstream>

class Cartridge {
   public:
    std::string rom_title;
    bool cgb_game = false;
    uint8_t mbc_type = 0x0;

    MBC *mbc = nullptr;

    uint8_t *memory = nullptr;
    uint8_t *ram = nullptr;

    int rom_banks_count = 0;
    int ram_banks_count = 0;

    Cartridge(std::string rom, std::string save_file = "");

    void load_game_rom(std::string location);
    void detect_mbc_type(uint8_t type);
    int get_ram_banks_count(uint8_t type);

    uint8_t mbc_read(uint16_t address) { return mbc->read_byte(address); };
    void mbc_write(uint16_t address, uint8_t value) { mbc->write_byte(address, value); };

    // Size in bytes of the cartridge's battery-backed RAM (0 if the game has none)
    size_t ram_size() const;

    // Save files hold a 16-byte title followed by the cartridge RAM
    bool load_save_state(std::string save_file);
    bool write_save_state();
    std::string latest_save_file();  // newest file in saves/ for this game, or "" if none

    void printInfo();
};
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
    std::string rom_path;   // where the ROM was loaded from (used by Reload)
    std::string save_path;  // save file loaded at start / written by the last Save
    bool cgb_game = false;
    uint8_t mbc_type = 0x0;

    MBC *mbc = nullptr;

    uint8_t *memory = nullptr;
    uint8_t *ram = nullptr;

    int rom_banks_count = 0;
    int ram_banks_count = 0;
    int ram_size = 0;  // size of the save RAM in bytes

    Cartridge(std::string rom, std::string save_file = "");
    ~Cartridge();

    void load_game_rom(std::string location);
    void detect_mbc_type(uint8_t type);
    int get_ram_banks_count(uint8_t type);

    uint8_t mbc_read(uint16_t address) { return mbc->read_byte(address); };
    void mbc_write(uint16_t address, uint8_t value) { mbc->write_byte(address, value); };

    void load_save_state(std::string save_file);
    bool write_save_state();

    void printInfo();
};
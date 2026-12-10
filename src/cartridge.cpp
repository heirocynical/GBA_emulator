#include "cartridge.h"

#include <algorithm>
#include <cctype>

Cartridge::Cartridge(std::string rom, std::string save_file) {
    rom_path = rom;
    save_path = save_file;
    load_game_rom(rom);
    load_save_state(save_file);
}

Cartridge::~Cartridge() {
    delete mbc;
    delete[] memory;
    delete[] ram;
}

void Cartridge::load_game_rom(std::string location) {
    std::ifstream GAME_ROM(location, std::ios::binary);
    GAME_ROM.seekg(0, std::ios::end);
    long size = GAME_ROM.tellg();
    if (size % (16 * 1024) != 0) {
        std::cout << "Size must be a multiple of 16 KB" << std::endl;
        return;
    }

    memory = new uint8_t[size];

    GAME_ROM.seekg(std::ios::beg);
    GAME_ROM.read((char *)memory, size);

    rom_banks_count = size / 0x4000;
    ram_banks_count = get_ram_banks_count(memory[0x149]);
    ram_size = ram_banks_count * 0x2000;
    ram = new uint8_t[ram_size]();

    rom_title = std::string(memory + 0x134, memory + 0x143);
    rom_title = rom_title.substr(0, rom_title.find('\0'));  // drop the NUL padding
    cgb_game = memory[0x143] == 0x80 || memory[0x143] == 0xC0;
    mbc_type = memory[0x147];

    detect_mbc_type(memory[0x147]);

    this->printInfo();
}

void Cartridge::detect_mbc_type(uint8_t type) {
    switch (type) {
        case 0x00:
        case 0x08:
        case 0x09:
            mbc = new MBC0(memory);
            break;
        case 0x01:
        case 0x02:
        case 0x03:{
            bool is_multicart = rom_banks_count == 64 &&
                                memory[0x40104] == 0xCE &&
                                memory[0x40105] == 0xED;

            if (is_multicart) {
                mbc = new MBC1M(memory, ram, rom_banks_count, ram_banks_count);
            } else {
                mbc = new MBC1(memory, ram, rom_banks_count, ram_banks_count);
            }
            break;
        }
        case 0x05:
        case 0x06:
            delete[] ram;
            ram_size = 0x200;
            ram = new uint8_t[ram_size]();
            mbc = new MBC2(memory, ram, rom_banks_count, 0);
            break;
        case 0x0F:
        case 0x10:
        case 0x11:
        case 0x12:
        case 0x13:
            mbc = new MBC3(memory, ram, rom_banks_count, ram_banks_count);
            break;
        case 0x19:
        case 0x1A:
        case 0x1B:
        case 0x1C:
        case 0x1D:
        case 0x1E:
            mbc = new MBC5(memory, ram, rom_banks_count, ram_banks_count);
            break;
        default:
            std::cout << "Unsupported MBC type: " << type << std::endl;
            exit(1);
    }
}

int Cartridge::get_ram_banks_count(uint8_t type) {
    switch (type) {
        case 0x00:
            return 0;
            break;
        case 0x01:
            return 0;
            break;
        case 0x02:
            return 1;
            break;
        case 0x03:
            return 4;
            break;
        case 0x04:
            return 16;
            break;
        case 0x05:
            return 8;
            break;
        default:
            std::cout << "Incorrect RAM type: " << type << std::endl;
            exit(1);
    }
}

// Save file layout: 16 bytes of ROM title (NUL padded), then the cartridge RAM.
static const int SAVE_TITLE_BYTES = 16;

void Cartridge::load_save_state(std::string save_file) {
    if (save_file.empty())
        return;

    std::ifstream save(save_file, std::ios::binary | std::ios::ate);
    if (!save) {
        std::cout << "Could not open the save file. Save not loaded." << std::endl;
        return;
    }

    std::streamoff size = save.tellg();
    if (size != SAVE_TITLE_BYTES + ram_size) {
        std::cout << "Save file possibly corrupted. Save not loaded." << std::endl;
        return;
    }

    char title[SAVE_TITLE_BYTES];
    save.seekg(0, std::ios::beg);
    save.read(title, sizeof(title));
    if (rom_title != std::string(title, std::find(title, title + SAVE_TITLE_BYTES, '\0'))) {
        std::cout << "This save file is not for this rom. Save not loaded." << std::endl;
        return;
    }

    save.read(reinterpret_cast<char *>(ram), ram_size);
    std::cout << "Save file loaded successfully" << std::endl;
}

bool Cartridge::write_save_state() {
    if (ram_size == 0) {
        std::cout << "This cartridge has no save RAM." << std::endl;
        return false;
    }

    // Write back to the file we loaded from / saved to before, otherwise saves/<title>.sav
    std::string path = save_path;
    if (path.empty()) {
        std::string name = rom_title;
        for (char &c : name)
            if (!std::isalnum(static_cast<unsigned char>(c)))
                c = '_';
        if (name.empty())
            name = "game";

        std::filesystem::create_directory("saves");
        path = "saves/" + name + ".sav";
    }

    std::ofstream out(path, std::ios::binary);
    if (!out) {
        std::cout << "Could not write " << path << std::endl;
        return false;
    }

    char title[SAVE_TITLE_BYTES] = {0};
    std::memcpy(title, rom_title.data(), std::min<size_t>(rom_title.size(), SAVE_TITLE_BYTES - 1));
    out.write(title, sizeof(title));
    out.write(reinterpret_cast<const char *>(ram), ram_size);
    out.flush();
    if (!out) {
        std::cout << "Failed while writing " << path << std::endl;
        return false;
    }

    save_path = path;  // Reload picks this file up again
    std::cout << "Saved to: " << path << std::endl;
    return true;
}

void Cartridge::printInfo() {
    std::cout << "Rom Title: " << rom_title << std::endl;
    std::cout << "CGB Game: " << (cgb_game ? "Yes" : "No") << std::endl;
    std::cout << "MBC: " << +mbc_type << std::endl;
    std::cout << "ROM Banks: " << rom_banks_count << std::endl;
    std::cout << "RAM Banks: " << ram_banks_count << std::endl;
}
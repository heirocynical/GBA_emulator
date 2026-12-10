#include "cartridge.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <system_error>
#include <vector>

// The ROM title is 15 bytes in the cartridge header and often contains zero bytes.
// Save files store it in a fixed 16-byte field so a save can be matched to its game.
static void make_title_field(const std::string &rom_title, char out[16]) {
    std::memset(out, 0, 16);
    std::memcpy(out, rom_title.data(), std::min<size_t>(rom_title.size(), 15));
}

// Title made safe to use inside a file name
static std::string safe_title(const std::string &rom_title) {
    std::string name;
    for (char c : rom_title) {
        if (c == '\0')
            break;
        name += (std::isalnum(static_cast<unsigned char>(c)) || c == '-') ? c : '_';
    }
    return name.empty() ? "game" : name;
}

Cartridge::Cartridge(std::string rom, std::string save_file) {
    load_game_rom(rom);
    load_save_state(save_file);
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
    ram = new uint8_t[ram_banks_count * 0x2000]();

    rom_title = std::string(memory + 0x134, memory + 0x143);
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
            ram = new uint8_t[0x200]();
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

size_t Cartridge::ram_size() const {
    if (mbc_type == 0x05 || mbc_type == 0x06)  // MBC2 has 512 half-bytes built in
        return 0x200;
    return static_cast<size_t>(ram_banks_count) * 0x2000;
}

bool Cartridge::load_save_state(std::string save_file) {
    if (save_file.empty())
        return false;

    const size_t size = ram_size();
    if (size == 0) {
        std::cout << "This game has no save RAM. Save not loaded." << std::endl;
        return false;
    }

    std::ifstream SAVE(save_file, std::ios::binary);
    if (!SAVE) {
        std::cout << "Could not open the save file. Save not loaded." << std::endl;
        return false;
    }

    SAVE.seekg(0, std::ios::end);
    std::streamoff file_size = SAVE.tellg();
    if (file_size != static_cast<std::streamoff>(16 + size)) {
        std::cout << "Save file possibly corrupted. Save not loaded." << std::endl;
        return false;
    }

    char title[16];
    char save_title[16];
    make_title_field(rom_title, title);

    SAVE.seekg(0, std::ios::beg);
    SAVE.read(save_title, sizeof(save_title));
    if (!SAVE || std::memcmp(title, save_title, sizeof(title)) != 0) {
        std::cout << "This save file is not for this rom. Save not loaded." << std::endl;
        return false;
    }

    // Read everything first so a failed read cannot leave the RAM half overwritten
    std::vector<uint8_t> data(size);
    SAVE.read(reinterpret_cast<char *>(data.data()), size);
    if (!SAVE) {
        std::cout << "Could not read the save file. Save not loaded." << std::endl;
        return false;
    }
    std::memcpy(ram, data.data(), size);

    std::cout << "Save file loaded successfully" << std::endl;
    return true;
}

bool Cartridge::write_save_state() {
    const size_t size = ram_size();
    if (size == 0) {
        std::cout << "This game has no save RAM. Nothing to save." << std::endl;
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories("saves", ec);

    auto t = std::time(nullptr);
    std::tm tm = *std::localtime(&t);
    std::ostringstream oss;
    oss << "saves/" << safe_title(rom_title) << "_" << std::put_time(&tm, "%Y-%m-%d_%H-%M-%S") << ".save";
    std::string filename = oss.str();

    std::ofstream out(filename, std::ios::binary);
    if (!out) {
        std::cout << "Could not create " << filename << std::endl;
        return false;
    }

    char title[16];
    make_title_field(rom_title, title);
    out.write(title, sizeof(title));
    out.write(reinterpret_cast<const char *>(ram), size);
    out.flush();
    if (!out) {
        std::cout << "Could not write " << filename << std::endl;
        return false;
    }

    std::cout << "Saved state to: " << filename << std::endl;
    return true;
}

std::string Cartridge::latest_save_file() {
    namespace fs = std::filesystem;

    const size_t size = ram_size();
    if (size == 0)
        return "";

    char title[16];
    make_title_field(rom_title, title);

    fs::path best;
    fs::file_time_type best_time;
    bool found = false;

    std::error_code ec;
    for (fs::directory_iterator it("saves", ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entry_ec;
        const fs::directory_entry &entry = *it;

        if (!entry.is_regular_file(entry_ec) || entry.path().extension() != ".save")
            continue;
        if (entry.file_size(entry_ec) != 16 + size)
            continue;

        // Only use files that were saved by this game
        std::ifstream file(entry.path(), std::ios::binary);
        char file_title[16];
        if (!file.read(file_title, sizeof(file_title)) || std::memcmp(title, file_title, sizeof(title)) != 0)
            continue;

        fs::file_time_type time = entry.last_write_time(entry_ec);
        if (entry_ec)
            continue;
        if (!found || time > best_time) {
            best = entry.path();
            best_time = time;
            found = true;
        }
    }

    return found ? best.string() : "";
}

void Cartridge::printInfo() {
    std::cout << "Rom Title: " << rom_title << std::endl;
    std::cout << "CGB Game: " << (cgb_game ? "Yes" : "No") << std::endl;
    std::cout << "MBC: " << +mbc_type << std::endl;
    std::cout << "ROM Banks: " << rom_banks_count << std::endl;
    std::cout << "RAM Banks: " << ram_banks_count << std::endl;
}

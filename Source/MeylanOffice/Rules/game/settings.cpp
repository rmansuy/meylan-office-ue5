#include "game/settings.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>

#include "core/file_path.h"

Settings Settings::load(const std::string& path) {
    Settings read;
    std::ifstream file(file_path(path));
    for (std::string line; std::getline(file, line);) {
        std::istringstream words(line);
        std::string name;
        int value;
        if (!(words >> name)) continue;
        if (name == "address") words >> read.address;
        if (!(words >> value)) continue;
        if (name == "music") read.music = value;
        if (name == "voices") read.voices = value;
        if (name == "noises") read.noises = value;
        if (name == "mouse") read.mouse = value;
        if (name == "image") read.image = value;
        if (name == "full_screen") read.full_screen = value != 0;
        if (name == "difficulty") read.difficulty = static_cast<Difficulty>(value);
        if (name == "host_watches") read.host_watches = value != 0;
        if (name == "mode") read.mode = static_cast<Mode>(value);
    }
    read.repair();
    return read;
}

void Settings::save(const std::string& path) const {
    const auto file = file_path(path);
    std::error_code ignored;  // without the folder, nothing is written: the game goes on
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), ignored);
    std::ofstream(file) << "music " << music << "\nvoices " << voices << "\nnoises " << noises << "\nmouse " << mouse << "\nimage " << image
                        << "\nfull_screen " << full_screen << "\ndifficulty " << static_cast<int>(difficulty) << "\nmode " << static_cast<int>(mode) << "\nhost_watches " << host_watches << "\naddress " << address << '\n';
}

void Settings::repair() {
    for (int* loud : {&music, &voices, &noises}) *loud = std::clamp(*loud, 0, kLoudest);
    mouse = std::clamp(mouse, kSlowest, kFastest);
    image = std::clamp(image, 0, static_cast<int>(std::size(kImages)) - 1);
    difficulty = static_cast<Difficulty>(std::clamp(static_cast<int>(difficulty), 0, static_cast<int>(Difficulty::Count) - 1));
    mode = static_cast<Mode>(std::clamp(static_cast<int>(mode), 0, static_cast<int>(Mode::Count) - 1));
    std::erase_if(address, [](char letter) { return !in_address(letter); });
    address.resize(std::min(address.size(), kLongestAddress));
}

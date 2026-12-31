#include "game/voice_lines.h"

#include <fstream>
#include <stdexcept>

#include "core/file_path.h"

VoiceLines VoiceLines::load(const std::string& path) {
    std::ifstream file(file_path(path));
    if (!file) throw std::runtime_error("Cannot open " + path);
    VoiceLines read;
    std::string sound;
    for (std::string line; std::getline(file, line);) {
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[')
            sound = line.substr(1, line.find(']') - 1);
        else if (sound.empty())
            throw std::runtime_error(path + ": \"" + line + "\" is before the name of a sound");
        else
            read.lines_[sound].push_back(line);
    }
    return read;
}

std::string VoiceLines::text(const std::string& sound, std::size_t number) const {
    const auto found = lines_.find(sound);
    if (found == lines_.end() || number < 1 || number > found->second.size()) return {};
    return found->second[number - 1];
}

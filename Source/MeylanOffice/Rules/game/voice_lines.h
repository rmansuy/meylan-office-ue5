#pragma once

#include <map>
#include <string>
#include <vector>

// The words of what is said, to show them on the screen.
class VoiceLines {
public:
    VoiceLines() = default;
    // The name of the sound between brackets, then a line of the file for each of its recordings.
    static VoiceLines load(const std::string& path);

    // number: of the recording, from 1. Empty when it has no words.
    std::string text(const std::string& sound, std::size_t number) const;
    const std::map<std::string, std::vector<std::string>>& all() const { return lines_; }

private:
    std::map<std::string, std::vector<std::string>> lines_;  // by the name of the sound
};

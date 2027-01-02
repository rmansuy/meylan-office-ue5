#pragma once

#include <string>

#include "game/difficulty.h"
#include "game/mode.h"

// What the player chooses in the options, kept from one game to the next.
struct Settings {
    static constexpr int kLoudest = 10;
    static constexpr int kSlowest = 2, kFastest = 30;  // tenths of the usual speed of the mouse
    static constexpr int kImages[] = {720, 900, 1080, 0};  // lines drawn, 0 for all those of the window

    int music = 7;
    int voices = kLoudest;
    int noises = kLoudest;
    int mouse = 10;
    int image = 1;  // which one of kImages
    bool full_screen = false;
    Difficulty difficulty = Difficulty::Normal;
    Mode mode = Mode::Mission;  // with other players
    bool host_watches = false;  // without playing
    std::string address;  // of the last computer whose game was joined

    static constexpr std::size_t kLongestAddress = 21;  // with the port
    static bool in_address(char letter) { return (letter >= '0' && letter <= '9') || letter == '.' || letter == ':'; }

    // Without the file, or for what is wrong in it: the values above, or the closest good ones.
    static Settings load(const std::string& path);
    void save(const std::string& path) const;
    void repair();

    bool operator==(const Settings&) const = default;
};

#pragma once

#include <vector>

#include "game/controls.h"

class Archive;

// What a player asks for, and for how long: on their own computer, the frames do not last the same time.
struct Command {
    static constexpr float kLongest = 1.0f / 30;  // seconds

    Controls controls;
    float seconds = 0;
    float seen = -1;  // when, in the game, what the player sees on their screen was true; less than 0: now

    // A long frame, in several short ones: what is done once is only in the first one.
    static std::vector<Command> split(const Controls& controls, float seconds, float seen = -1);

    void sync(Archive& data);  // with reasonable values once it is read; not to start the game again
};

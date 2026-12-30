#include "game/difficulty.h"

namespace {

constexpr DifficultySpec kSpecs[] = {
    {"EASY", 0.5f, 1.5f, 0.85f},
    {"NORMAL", 1, 1, 1},
    {"HARD", 1.5f, 0.7f, 1.1f},
};

}  // namespace

const DifficultySpec& DifficultySpec::of(Difficulty difficulty) { return kSpecs[static_cast<int>(difficulty)]; }

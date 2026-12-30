#include "game/dice.h"

#include <algorithm>

Dice::Dice(std::uint32_t seed) : state_(seed) {}

float Dice::between(float low, float high) {
    // SplitMix64: close seeds give stories that have nothing in common.
    state_ += 0x9E3779B97F4A7C15u;
    std::uint64_t mixed = state_;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    mixed ^= mixed >> 31;
    return low + (high - low) * (static_cast<float>(mixed >> 40) / 16777216.0f);  // 24 bits: all that a float holds
}

bool Dice::chance(float probability) { return between(0, 1) < probability; }

std::size_t Dice::below(std::size_t count) {
    return std::min(static_cast<std::size_t>(between(0, static_cast<float>(count))), count - 1);
}

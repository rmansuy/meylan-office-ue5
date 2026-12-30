#pragma once

#include <cstddef>
#include <cstdint>

// Chance. The same seed always gives the same story: the tests need it.
class Dice {
public:
    explicit Dice(std::uint32_t seed = 1);

    float between(float low, float high);
    bool chance(float probability);     // 0 never, 1 always
    std::size_t below(std::size_t count);  // from 0 to count - 1

private:
    std::uint64_t state_;
};

#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "core/vec3.h"
#include "game/level.h"

class Archive;

// What is broken in the building, since the beginning of the game, and what has just broken.
class Wreckage {
public:
    // Dark: broken, but still there. Gone: only pieces are left.
    enum class State : std::uint8_t { Whole, Dark, Gone };

    struct Break {
        std::size_t what;  // in Level::fragiles
        Vec3 direction;    // of what broke it
    };

    explicit Wreckage(const Level& level) { restart(level); }

    void restart(const Level& level);
    void forget_news() { news_.clear(); }

    static std::optional<std::size_t> owner(const Level& level, const Box& block);  // none: a wall, a floor...

    // A bullet, or a blow, on this solid block.
    void hit(const Level& level, const Box& block, int damage, Vec3 direction);
    // The small things without walls that a bullet meets before `far`.
    void go_through(const Level& level, Vec3 from, Vec3 direction, float far, int damage);
    void hurt(const Level& level, std::size_t what, int damage, Vec3 direction);

    State state(std::size_t what) const { return states_[what]; }
    const std::vector<Break>& news() const { return news_; }  // during this frame
    int count() const { return count_; }  // changes when something breaks, and when all is whole again
    void sync(Archive& data);  // to copy it on another computer

private:
    void take_down(const Level& level, std::size_t what, State state, Vec3 direction);

    std::vector<int> left_;  // before each one breaks
    std::vector<State> states_;
    std::vector<Break> news_;
    int count_ = 0;
};

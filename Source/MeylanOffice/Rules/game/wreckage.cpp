#include "game/wreckage.h"

#include <algorithm>
#include <stdexcept>

#include "game/archive.h"

namespace {

constexpr float kOnTop = 0.15f;  // metres: how far above something the things it carries are

bool same(Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

}  // namespace

void Wreckage::restart(const Level& level) {
    states_.assign(level.fragiles.size(), State::Whole);
    left_.clear();
    for (const Fragile& fragile : level.fragiles) left_.push_back(fragile.spec().strength);
    news_.clear();
    count_ = 0;
}

std::optional<std::size_t> Wreckage::owner(const Level& level, const Box& block) {
    for (std::size_t i = 0; i < level.fragiles.size(); ++i)
        for (std::size_t one : level.fragiles[i].blocks)
            if (same(level.boxes[one].min, block.min) && same(level.boxes[one].max, block.max)) return i;
    return {};
}

void Wreckage::hit(const Level& level, const Box& block, int damage, Vec3 direction) {
    if (const auto what = owner(level, block)) hurt(level, *what, damage, direction);
}

void Wreckage::go_through(const Level& level, Vec3 from, Vec3 direction, float far, int damage) {
    for (std::size_t i = 0; i < level.fragiles.size(); ++i) {
        if (states_[i] != State::Whole || level.fragiles[i].decor.empty()) continue;
        const auto distance = level.fragiles[i].room.hit_by_ray(from, direction);
        if (distance && *distance < far) hurt(level, i, damage, direction);
    }
}

void Wreckage::hurt(const Level& level, std::size_t what, int damage, Vec3 direction) {
    if (states_[what] != State::Whole || damage <= 0) return;
    left_[what] -= damage;
    if (left_[what] <= 0) take_down(level, what, level.fragiles[what].spec().stays ? State::Dark : State::Gone, direction);
}

void Wreckage::take_down(const Level& level, std::size_t what, State state, Vec3 direction) {
    states_[what] = state;
    ++count_;
    news_.push_back({what, direction});
    if (state != State::Gone || !level.fragiles[what].spec().carries) return;
    Vec3 low = level.fragiles[what].room.min, high = level.fragiles[what].room.max;
    low.y += 0.05f;
    high.y += kOnTop;
    for (std::size_t i = 0; i < level.fragiles.size(); ++i)
        if (states_[i] != State::Gone && level.fragiles[i].kind != Fragile::Kind::Lamp && level.fragiles[i].kind != Fragile::Kind::Poster &&
            level.fragiles[i].kind != Fragile::Kind::Chair && (level.fragiles[i].room.min.y > low.y || level.fragiles[i].kind == Fragile::Kind::Cable) && level.fragiles[i].room.overlaps(low, high))
            take_down(level, i, State::Gone, direction);
}

void Wreckage::sync(Archive& data) {
    // Few things are broken: only these, each in two bytes.
    std::vector<std::uint16_t> broken;
    if (!data.reading())
        for (std::size_t i = 0; i < states_.size(); ++i)
            if (states_[i] != State::Whole) broken.push_back(static_cast<std::uint16_t>(i * 2 + (states_[i] == State::Gone)));
    broken.resize(data.sync_count(broken.size(), states_.size()));
    for (std::uint16_t& one : broken) {
        data.sync(one);
        const std::size_t what = one / 2;
        const State state = one % 2 ? State::Gone : State::Dark;
        if (what >= states_.size()) throw std::runtime_error("a packet breaks something that is not there");
        if (states_[what] == state) continue;
        states_[what] = state;
        ++count_;
        news_.push_back({what, {0, 1, 0}});
    }
}

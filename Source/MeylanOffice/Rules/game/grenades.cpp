#include "game/grenades.h"

#include <algorithm>
#include <cmath>

#include "game/archive.h"

namespace {

constexpr float kFuse = 2.2f;       // seconds
constexpr float kBetween = 0.8f;    // seconds
constexpr float kThrow = 13.0f;     // metres per second
constexpr float kUp = 2.5f;         // and a little upwards
constexpr float kGravity = 9.8f;
constexpr float kRadius = 0.05f;    // metres
constexpr float kBounce = 0.35f;    // of the speed, left after a wall
constexpr float kRolls = 0.72f;     // left along the floor at each bounce
constexpr float kHeard = 0.8f;      // metres per second: slower, it only rolls
constexpr float kFinest = 0.04f;    // metres: a longer step could go through a wall
constexpr float kFull = 2.0f;       // metres: all the damage
constexpr int kDamage = 320, kToPlayer = 80;

float share(float distance) { return std::clamp(1 - (distance - kFull) / (Grenades::kReach - kFull), 0.0f, 1.0f); }

}  // namespace

int Grenades::damage(float distance) { return static_cast<int>(std::lround(kDamage * share(distance))); }

int Grenades::damage_to_player(float distance) { return static_cast<int>(std::lround(kToPlayer * share(distance))); }

bool Grenades::toss(Vec3 from, Vec3 ahead, Vec3 carried) {
    if (left_ == 0 || ready_in_ > 0) return false;
    --left_;
    ++thrown_;
    ready_in_ = kBetween;
    flying_.push_back({from, ahead * kThrow + Vec3{0, kUp, 0} + carried, kFuse});
    return true;
}

void Grenades::start_wave(int wave) {
    if (wave <= wave_) return;
    wave_ = wave;
    left_ = std::max(left_, kPerWave);
}

void Grenades::update(const std::vector<Box>& walls, float dt) {
    blasts_.clear();
    ready_in_ = std::max(0.0f, ready_in_ - dt);
    for (Grenade& grenade : flying_) {
        move(grenade, walls, dt);
        grenade.fuse -= dt;
        if (grenade.fuse <= 0) blasts_.push_back(grenade.place);
    }
    std::erase_if(flying_, [](const Grenade& grenade) { return grenade.fuse <= 0; });
}

void Grenades::move(Grenade& grenade, const std::vector<Box>& walls, float dt) {
    grenade.speed.y -= kGravity * dt;
    const Vec3 size{kRadius, kRadius, kRadius};
    const float fast = std::sqrt(dot(grenade.speed, grenade.speed));
    const int steps = 1 + static_cast<int>(fast * dt / kFinest);
    const float part = dt / static_cast<float>(steps);
    grenade.turned += std::min(fast, 6.0f) * 2 * dt;
    for (int step = 0; step < steps; ++step)
        for (int axis = 0; axis < 3; ++axis) {
            const float before = grenade.place[axis];
            grenade.place[axis] += grenade.speed[axis] * part;
            if (std::none_of(walls.begin(), walls.end(), [&](const Box& box) { return box.overlaps(grenade.place - size, grenade.place + size); })) continue;
            grenade.place[axis] = before;
            if (std::abs(grenade.speed[axis]) > kHeard) ++bounces_;
            grenade.speed[axis] *= -kBounce;
            if (axis == 1) grenade.speed.x *= kRolls, grenade.speed.z *= kRolls;
        }
}

void Grenades::sync(Archive& data) {
    flying_.resize(data.sync_count(flying_.size(), 20));
    for (Grenade& grenade : flying_) {
        data.sync(grenade.place);
        data.sync(grenade.speed);
        data.sync(grenade.fuse);
        data.sync(grenade.turned);
    }
    for (int* count : {&left_, &wave_, &thrown_, &bounces_}) data.sync_short(*count);
    data.sync(ready_in_);
}

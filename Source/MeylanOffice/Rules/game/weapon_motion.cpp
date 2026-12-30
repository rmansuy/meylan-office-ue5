#include "game/weapon_motion.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

constexpr float kWalk = 4;               // metres per second
constexpr float kStrongest = 1.5f;       // when running
constexpr float kAnglePerMetre = 2.1f;   // two steps are 3 m long: long, but calm
constexpr float kSettle = 9;             // per second
constexpr float kCatchUp = 11;           // per second
constexpr float kLatest = 0.09f;         // radians
constexpr float kPartLate = 0.5f;        // of each turn of the eyes

float follow(float late, float moved, float dt) {
    return std::clamp(late * std::exp(-kCatchUp * dt) + moved * kPartLate, -kLatest, kLatest);
}

}  // namespace

void WeaponMotion::update(float turn, float look_up, float speed, float dt) {
    const float wanted = std::min(speed / kWalk, kStrongest);
    strength_ += (wanted - strength_) * (1 - std::exp(-kSettle * dt));
    steps_ = std::fmod(steps_ + speed * kAnglePerMetre * dt, 2 * std::numbers::pi_v<float>);
    late_turn_ = follow(late_turn_, turn, dt);
    late_look_ = follow(late_look_, look_up, dt);
}

float WeaponMotion::swing_x() const { return 0.012f * strength_ * std::sin(steps_); }

// Lowest at each step: twice as often as from side to side.
float WeaponMotion::swing_y() const { return -0.008f * strength_ * (1 - std::cos(2 * steps_)) / 2; }

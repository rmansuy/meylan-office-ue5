#include "game/daylight.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {

constexpr float kSpeed = 1.0f / 90;     // of the whole afternoon, per second: nobody sees the sun move
constexpr float kAfterwards = 1.0f / 30;  // once the game is won

// Where the sun is: how high, in degrees, and where it goes around, from the north to the east.
struct Hour {
    float night, high, around;
};
constexpr std::array<Hour, 5> kHours{{{0, 52, 35}, {0.27f, 27, -12}, {0.54f, 9, -38}, {0.8f, -4, -52}, {1, -20, -70}}};
constexpr float kMoonHigh = 27, kMoonAround = 93;

Vec3 towards(float high, float around) {
    constexpr float kDegree = 3.1415927f / 180;
    return {std::cos(high * kDegree) * std::sin(around * kDegree), std::sin(high * kDegree), -std::cos(high * kDegree) * std::cos(around * kDegree)};
}

}  // namespace

float Daylight::of_wave(int wave, int waves) {
    if (waves < 2) return 0;
    return kDusk * static_cast<float>(std::clamp(wave, 1, waves) - 1) / static_cast<float>(waves - 1);
}

void Daylight::follow(const Game& game, float dt) {
    if (!game.mission() && !game.match()) return;
    const float wanted = game.hunt() ? kDusk * (1 - game.hunt()->left() / Hunt::kLasts) : game.match() ? kDusk * (1 - game.match()->left() / Deathmatch::kLasts) : game.won() ? 1 : of_wave(game.mission()->wave(), Mission::waves());
    if (elapsed_ < 0 || game.elapsed() < elapsed_) night_ = wanted;  // a new game
    elapsed_ = game.elapsed();
    if (game.ride().on()) night_ = wanted;  // behind the dark
    go_to(wanted, game.won() ? kAfterwards : kSpeed, dt);
}

void Daylight::go_to(float night, float speed, float dt) { night_ += std::clamp(night - night_, -speed * dt, speed * dt); }

Vec3 Daylight::to_sun() const {
    for (std::size_t i = 1; i < kHours.size(); ++i) {
        const Hour &a = kHours[i - 1], &b = kHours[i];
        if (night_ > b.night && i + 1 < kHours.size()) continue;
        const float part = std::clamp((night_ - a.night) / (b.night - a.night), 0.0f, 1.0f);
        return towards(a.high + (b.high - a.high) * part, a.around + (b.around - a.around) * part);
    }
    return towards(kHours[0].high, kHours[0].around);
}

Vec3 Daylight::to_moon() const { return towards(kMoonHigh, kMoonAround); }

float Daylight::moon() const {
    if (night_ > kDusk) return 1 - 0.65f * (night_ - kDusk) / (1 - kDusk);
    return std::clamp((night_ - 0.66f) / (kDusk - 0.66f), 0.0f, 1.0f);
}

float Daylight::stars() const { return std::clamp((night_ - 0.72f) / 0.28f, 0.0f, 1.0f); }

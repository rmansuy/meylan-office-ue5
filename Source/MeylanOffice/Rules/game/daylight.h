#pragma once

#include "core/vec3.h"
#include "game/game.h"

// The time of the day: each wave comes later than the one before. The last one fights at dusk, and the
// night is only black once the game is won.
class Daylight {
public:
    Daylight() = default;
    explicit Daylight(float night) : night_(night) {}

    void follow(const Game& game, float dt);  // after each Game::update

    void go_to(float night, float speed, float dt);

    float night() const { return night_; }   // from 0, the afternoon, to 1, the middle of the night
    Vec3 to_sun() const;                     // of length 1; under the horizon at night
    Vec3 to_moon() const;
    float moon() const;                      // its light, from 0 to 1: the most at dusk, so that the last wave can be seen
    float stars() const;                     // the same

    static float of_wave(int wave, int waves);  // night() during this wave
    static constexpr float kDusk = 0.8f;        // of the last one

private:
    float night_ = 0;
    float elapsed_ = -1;
};

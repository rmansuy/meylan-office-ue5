#pragma once

#include "game/game.h"

// Decides which music goes with the fight: none while it is calm, a soft one at the end.
class MusicDirector {
public:
    enum class Mood { Calm, Fight, Boss, Ending };

    // To call after each Game::update.
    Mood follow(const Game& game, float dt);
    Mood mood() const { return mood_; }
    int fights() const { return fights_; }  // since the beginning: for another music each time

private:
    static bool fighting(const Game& game, int shots, int wounds);

    Mood mood_ = Mood::Calm;
    float quiet_ = 0;  // seconds since the last thing that happened
    int fights_ = 0;
    float elapsed_ = 0;
    int shots_ = 0, wounds_ = 0;  // one frame before
};

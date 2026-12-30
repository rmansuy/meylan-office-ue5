#pragma once

#include <map>
#include <vector>

#include "core/vec3.h"
#include "game/dice.h"
#include "game/game.h"

// The blood of the hackers on the walls, on the floors and on the furniture. Only to be seen: it
// follows the game, and changes nothing in it. Lolo and the player never bleed.
class Blood {
public:
    struct Stain {
        Vec3 place;
        Vec3 out;            // away from the surface, of length 1
        float size;          // metres, from the middle to the edge, once it has spread
        float seed;          // from 0 to 1: its shape
        bool pool = false;   // under a body: it spreads slowly
        float age = 0;       // seconds

        float shown() const;  // its size now
        float run() const;    // how far it has run down the wall: from 0 to 1
    };

    void follow(const Game& game, float dt);  // after each Game::update
    const std::vector<Stain>& stains() const { return stains_; }

private:
    // Drops that leave from there, this way, more or less aside, and stop on the first thing they meet.
    void spray(const Game& game, Vec3 from, Vec3 way, float aside, int drops, float smallest, float largest);
    void add(const Stain& stain);

    std::vector<Stain> stains_;
    std::map<int, int> health_;  // of each hacker, one frame before
    Dice dice_;
    float elapsed_ = 0;
};

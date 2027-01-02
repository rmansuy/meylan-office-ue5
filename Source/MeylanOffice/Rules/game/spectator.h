#pragma once

#include <optional>
#include <string>

#include "core/camera.h"
#include "game/controls.h"
#include "game/game.h"

// The host who does not play: goes from one player to the next, through their eyes, from behind them, or free to fly
// around. What it shows is read in the game; it changes nothing in it but the player that is watched.
class Spectator {
public:
    enum class View { Eyes, Behind, Free, Count };
    struct Orders {
        int next = 0;                // +1 or -1: the player after, or before
        std::optional<int> player;   // this one
        bool change_view = false;
        Controls fly;                // for the free view
    };

    void follow(Game& game, const Orders& orders, float dt);  // each frame, after the game
    bool sees_somebody() const { return sees_; }              // nobody: the players are still to come
    View view() const { return view_; }
    const Camera& camera() const { return camera_; }

    // Where a player is, in a few words: the name of the room, "OUTSIDE", or the floor.
    static std::string place(const Game& game, const Player& player);

private:
    void look(const Game& game, float dt);

    View view_ = View::Eyes;
    Camera camera_;
    bool sees_ = false;
    bool jumps_ = true;  // to another view: without gliding
};

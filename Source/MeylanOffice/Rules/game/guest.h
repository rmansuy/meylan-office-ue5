#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "game/archive.h"
#include "game/command.h"
#include "game/events.h"
#include "game/game.h"

// A computer that plays the game of a Host. What the player does is seen at once, without waiting for the
// host; when it tells where they really are, what it does not know yet is done again from there.
class Guest {
public:
    enum class State { Waiting, Playing, Silent, OtherVersion };  // Silent: nothing comes from the host any more

    explicit Guest(Game& game);  // with the same map as the one of the host; it must stay

    void hear(Archive::Bytes packet);  // from the host; a wrong one is forgotten
    void play(const Controls& mine, float dt);
    Archive::Bytes packet() const;     // to send after each play()

    State state() const { return state_; }

private:
    struct News {  // a packet, once it is read
        std::uint32_t told = 0, story = 0, done = 0;
        std::uint8_t player = 0;
        Mode mode = Mode::Mission;
    };
    void read(const Archive::Bytes& packet);

    Game& game_;
    std::uint32_t map_;
    State state_ = State::Waiting;
    std::vector<Archive::Bytes> heard_;  // since the last frame
    std::deque<Command> asked_;          // that the host has perhaps not done yet
    std::uint32_t last_ = 0;             // the number of the last one of asked_; the first one is 1
    std::uint32_t told_ = 0;             // the last packet of the host
    std::uint32_t story_ = 0;
    Events events_;                      // to show during this frame
    float since_ = 0;                    // seconds since the last packet
    float seen_ = -1;                    // see Command
    bool again_ = false;                 // they want to play again
};

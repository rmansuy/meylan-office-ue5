#pragma once

#include <cstdint>
#include <deque>
#include <map>

#include "game/archive.h"
#include "game/command.h"
#include "game/events.h"
#include "game/game.h"

// The computer that decides: it plays the game with what the guests ask for, and tells them what happens.
// How the packets travel is not its business; some may be lost, or come in another order.
class Host {
public:
    static constexpr std::uint8_t kVersion = 1;           // of the packets: to change with them
    static constexpr float kBetweenPackets = 1.0f / 20;  // seconds

    explicit Host(Game& game);  // it must stay

    int join();  // a guest: their number. Throws std::runtime_error when there is no room
    void leave(int player);
    void hear(int player, const Archive::Bytes& packet);  // from this guest; a wrong one is forgotten

    void play(const Controls& mine, float dt);
    const std::map<int, Archive::Bytes>& packets() const { return packets_; }  // to send now, by the number of the guest

private:
    struct Guest {
        std::deque<Command> asked;    // not done yet
        std::uint32_t received = 0;   // the number of the last one; the first one is 1
        std::uint32_t done = 0;
        float allowed = 0;            // seconds they may play: nobody is faster than the others
    };
    std::vector<Command> take(Guest& guest, float dt);
    void tell();

    Game& game_;
    std::uint32_t map_;
    std::map<int, Guest> guests_;
    std::map<int, Archive::Bytes> packets_;
    Events now_, before_;          // since the last packets, and between the two before
    std::uint32_t told_ = 0;       // how many times
    float next_ = 0;               // seconds before the next packets
};

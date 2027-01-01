#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "game/pickup.h"

class Archive;

// What is left to take. Something taken is there again two waves later or, in a deathmatch, after some time: the
// stronger it is, the longer.
class Pickups {
public:
    static constexpr int kBackAfter = 2;  // waves
    enum class Clock { Waves, Seconds };

    Pickups() = default;
    explicit Pickups(const std::vector<PickupPlace>& places, Clock clock = Clock::Waves);

    static int seconds_away(PickupKind kind);

    void update(int now, float dt);  // now: the wave, or the seconds since the beginning
    void take(std::size_t which, int player = 0);

    bool there(std::size_t which) const { return back_at_[which] <= now_; }
    const std::vector<PickupPlace>& places() const { return places_; }
    int taken() const { return taken_; }               // since the beginning
    std::optional<PickupKind> news() const;            // what has just been taken, for a few seconds
    int taken_by() const { return by_; }               // the number of the last player who took something

    void sync(Archive& data);  // to copy it on another computer
    void fade(float dt);       // the news

private:
    std::vector<PickupPlace> places_;
    Clock clock_ = Clock::Waves;
    std::vector<int> back_at_;  // when each of them is there
    int now_ = 0;
    int taken_ = 0;
    int by_ = 0;
    PickupKind last_ = PickupKind::FirstAid;
    float news_ = 0;  // seconds
};

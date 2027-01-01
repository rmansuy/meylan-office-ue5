#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "game/pickup.h"

class Archive;

// What is left to take. Something taken is there again two waves later.
class Pickups {
public:
    static constexpr int kBackAfter = 2;  // waves

    Pickups() = default;
    explicit Pickups(const std::vector<PickupPlace>& places);

    void update(int wave, float dt);
    void take(std::size_t which, int player = 0);

    bool there(std::size_t which) const { return back_at_[which] <= wave_; }
    const std::vector<PickupPlace>& places() const { return places_; }
    int taken() const { return taken_; }               // since the beginning
    std::optional<PickupKind> news() const;            // what has just been taken, for a few seconds
    int taken_by() const { return by_; }               // the number of the last player who took something

    void sync(Archive& data);  // to copy it on another computer
    void fade(float dt);       // the news

private:
    std::vector<PickupPlace> places_;
    std::vector<int> back_at_;  // the wave when each of them is there
    int wave_ = 0;
    int taken_ = 0;
    int by_ = 0;
    PickupKind last_ = PickupKind::FirstAid;
    float news_ = 0;  // seconds
};

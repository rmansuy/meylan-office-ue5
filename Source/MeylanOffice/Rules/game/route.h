#pragma once

#include <vector>

#include "game/dice.h"
#include "game/nav_grid.h"

// Somewhere to go, with the way to it from everywhere.
struct Place {
    int point = 0;
    NavGrid::Field distances;
};

// Going somewhere by a place chosen at random, so that nobody always takes the shortest way.
class Route {
public:
    // Chooses a place to go by, among those that make the way longer by at most `longer` metres.
    // to_goal: the way to the end. Without such a place, the way is straight.
    void choose(const std::vector<Place>& corners, const NavGrid::Field& to_goal, int from, float longer, Dice& dice);
    void go_by(const Place& place) { by_ = &place; }  // the place must stay
    void go_straight() { by_ = nullptr; }

    bool turns_aside() const { return by_ != nullptr; }
    const NavGrid::Field& way(const NavGrid::Field& to_goal) const { return by_ ? by_->distances : to_goal; }

private:
    const Place* by_ = nullptr;  // it must stay
};

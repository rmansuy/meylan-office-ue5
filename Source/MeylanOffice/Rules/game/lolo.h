#pragma once

#include <vector>

#include "game/character.h"
#include "game/hacker.h"
#include "game/nav_grid.h"

// The head of IT: runs from one hiding place to another, and punches the hackers who come too
// close. It hurts them a little and stops them for a moment, no more.
class Lolo {
public:
    // Somewhere to go, with the way to it from everywhere.
    struct Place {
        int point = 0;
        NavGrid::Field distances;
    };

    Lolo() = default;
    Lolo(const NavGrid& grid, int home, float yaw);

    // places: the desk first, then the hiding places. to_lolo: the way to Lolo.
    void update(const NavGrid& grid, const std::vector<Place>& places, const NavGrid::Field& to_lolo,
                std::vector<Hacker>& hackers, float dt);
    void be_carried(const Character& kidnapper);

    const Character& body() const { return body_; }
    bool hidden() const { return hidden_; }     // crouched in a hiding place
    float punch() const { return punch_; }      // 1 when the fist leaves, then down to 0
    int punches() const { return punches_; }    // that hit somebody
    Vec3 chest() const;                         // what the hackers look for

private:
    void fight(std::vector<Hacker>& hackers, float dt);
    std::size_t safest(const std::vector<Place>& places, const std::vector<Hacker>& hackers) const;

    Character body_;
    float home_yaw_ = 0;
    std::size_t going_to_ = 0;  // one of the places
    float thinking_ = 0;        // seconds before choosing again
    float breath_ = 1;          // 1 rested, 0 exhausted
    float punch_ = 0;
    float rest_ = 0;            // seconds before the next punch
    int punches_ = 0;
    bool hidden_ = false;
};

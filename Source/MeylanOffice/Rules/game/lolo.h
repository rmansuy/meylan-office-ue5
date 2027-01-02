#pragma once

#include <vector>

#include "game/character.h"
#include "game/dice.h"
#include "game/hacker.h"
#include "game/nav_grid.h"
#include "game/route.h"

class Archive;

// The head of IT: runs from one hiding place to another, and punches the hackers who come too
// close. It hurts them a little and stops them for a moment, no more: with the axe of the office, it hurts.
class Lolo {
public:
    Lolo() = default;
    Lolo(const NavGrid& grid, int home, float yaw);

    // places: the desk first, then the hiding places. corners: where Lolo may go by. to_lolo: the way to Lolo.
    // axe: where the one of Lolo waits, if there is one.
    void update(const NavGrid& grid, const std::vector<Place>& places, const std::vector<Place>& corners,
                const NavGrid::Field& to_lolo, std::vector<Hacker>& hackers, Dice& dice, float dt, const Place* axe = nullptr);
    void be_carried(const Character& kidnapper);
    void be_played(Vec3 feet, float yaw, int point, bool down);  // by a player, who decides everything

    const Character& body() const { return body_; }
    bool hidden() const { return hidden_; }     // crouched in a hiding place
    float punch() const { return punch_; }      // 1 when the fist leaves, then down to 0
    int punches() const { return punches_; }    // that hit somebody
    bool has_axe() const { return has_axe_; }
    Vec3 chest() const;                         // what the hackers look for
    void sync(Archive& data);  // to copy it on another computer
    Character& body() { return body_; }         // to move Lolo between two packets
    void strike() { punch_ = 1; }               // seen from another computer
    void lower_fist(float dt);

private:
    void fight(std::vector<Hacker>& hackers, float dt);
    void hide_in(std::size_t place, const std::vector<Place>& places, const std::vector<Place>& corners, bool hurry, Dice& dice);
    std::size_t safest(const std::vector<Place>& places, const std::vector<Hacker>& hackers, bool move) const;

    Character body_;
    float home_yaw_ = 0;
    std::size_t going_to_ = 0;  // one of the places
    std::vector<float> tastes_; // how much Lolo likes each place now: it changes with each move
    Route route_;
    float patience_ = 0;        // seconds in the same hiding place
    float thinking_ = 0;        // seconds before choosing again
    float breath_ = 1;          // 1 rested, 0 exhausted
    float punch_ = 0;
    float rest_ = 0;            // seconds before the next punch
    int punches_ = 0;
    bool hidden_ = false;
    bool has_axe_ = false;
};

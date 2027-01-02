#pragma once

#include <array>
#include <optional>

#include "game/damage.h"

enum class WeaponKind { Pistol, Shotgun, MachineGun, Axe, Count };

// What makes a weapon different from the others.
struct WeaponSpec {
    const char* name;
    const char* sound;     // of a shot
    int magazine;          // shots before reloading
    float between_shots;   // seconds
    bool automatic;        // shoots as long as the trigger is held
    bool pump;             // reloads by itself after each shot
    float reload;          // seconds
    int pellets;           // in each shot
    float spread;          // how far from the middle they go, in metres at one metre
    Damage damage;         // of each pellet
    float spin_up;         // seconds for the barrels to turn before the first shot: 0 if they do not
    float kick;            // how much it jumps in the hands: 1 for the pistol
    float reach = 0;       // metres, for a weapon that strikes and never needs to be reloaded; 0: it shoots
    float strike = 0;      // seconds from the click to the blow
};

// What the player carries to reload a weapon.
struct AmmoSpec {
    int first;     // at the beginning; less than 0: it never ends
    int most;
    int each_wave;
    int each_box;
};

class Archive;

// The weapons of the player: which one is in the hands, what is left in each, reloading and changing.
// The axe must be found first; in a deathmatch, all but the pistol.
class Arsenal {
public:
    struct Wish {
        bool shoot = false;
        bool reload = false;
        std::optional<WeaponKind> take;
        int next = 0;  // +1 the next weapon, -1 the one before
    };

    Arsenal();
    static Arsenal only_pistol();

    static const WeaponSpec& spec(WeaponKind kind);
    static const AmmoSpec& ammo(WeaponKind kind);

    bool update(const Wish& wish, float dt);  // true when a shot leaves, or when a blow lands
    void find(WeaponKind kind);               // and takes it in the hands; only ammunition for one they already have
    void take_at_once(WeaponKind kind) { kind_ = wanted_ = kind, change_left_ = 0; }  // at the beginning
    bool needs_ammo() const;                  // for what they have, less than what can be carried
    void find_ammo();                         // a box, for all the weapons
    void start_wave(int wave);                // a few more shots, if it is a new one
    bool has(WeaponKind kind) const { return has_[static_cast<std::size_t>(kind)]; }

    WeaponKind kind() const { return kind_; }
    const WeaponSpec& spec() const { return spec(kind_); }
    int rounds() const { return rounds_[static_cast<std::size_t>(kind_)]; }
    int spare() const { return spare_[static_cast<std::size_t>(kind_)]; }  // to reload with; less than 0: no end
    int spare(WeaponKind kind) const { return spare_[static_cast<std::size_t>(kind)]; }
    bool out_of_ammo() const { return rounds() == 0 && spare() == 0; }
    bool reloading() const { return reload_left_ > 0; }
    float reloaded() const;    // from 0 when it starts to 1; 1 when not reloading
    float lowered() const;     // 0 in front of the eyes, 1 out of sight: to reload or to change
    float recoil() const { return recoil_; }  // 1 just after a shot, then down to 0
    float spin() const { return spin_; }      // how fast the barrels turn: 1 is enough to shoot
    float turned() const { return turned_; }  // the barrels, in radians
    float swing() const;      // of the axe: from 0, when it starts, to 1; 0 when it does not move
    int swings() const { return swings_; }    // started since the beginning
    int clicks() const { return clicks_; }    // shots without anything to shoot, since the beginning
    int reloads() const { return reloads_; }  // started since the beginning
    void sync(Archive& data);  // to copy it on another computer

private:
    void choose(const Wish& wish);
    void start_reload();
    void reload();
    void receive(int AmmoSpec::*how_many);
    void turn_barrels(bool wanted, float dt);
    int& left() { return rounds_[static_cast<std::size_t>(kind_)]; }

    WeaponKind kind_ = WeaponKind::Pistol;
    WeaponKind wanted_ = WeaponKind::Pistol;
    std::array<int, static_cast<std::size_t>(WeaponKind::Count)> rounds_{}, spare_{};
    int wave_ = 1;  // what the player has at the beginning is for the first wave
    float reload_left_ = 0;  // seconds
    float change_left_ = 0;  // seconds: the weapon is changed half-way
    float ready_in_ = 0;     // seconds before the next shot
    float recoil_ = 0;
    float spin_ = 0;
    float turned_ = 0;
    bool pulled_ = false;    // the trigger already did its work: it must be released first
    std::array<bool, static_cast<std::size_t>(WeaponKind::Count)> has_{true, true, true, false};
    float strike_in_ = 0;    // seconds before the blow; 0: none
    int swings_ = 0;
    int clicks_ = 0;
    int reloads_ = 0;
};

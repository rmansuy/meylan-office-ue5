#pragma once

#include "core/mat4.h"
#include "game/game.h"

// How the weapon and the two hands that hold it are placed, from the eyes, which look towards -Z.
// The axe goes up on the right, then down across the view.
class WeaponModel {
public:
    explicit WeaponModel(const Game& game);

    static Vec3 rest(WeaponKind kind);  // the top of the grip when nothing moves
    static float aside(WeaponKind kind);  // how much it is turned to the left, in radians: a long one shows its side

    WeaponKind kind() const { return kind_; }
    const Mat4& moved() const { return moved_; }  // from the place at rest to the place now
    float slide_back() const { return slide_back_; }  // 1 when the shot leaves, then quickly 0
    float pump_back() const { return pump_back_; }    // of the shotgun: 1 pulled, 0 in front
    float turned() const { return turned_; }          // the barrels of the machine gun, in radians
    float wrist() const { return wrist_; }  // the axe in the hands, in radians: more than 0 when it goes down
    float flash() const { return flash_; }            // as slide_back, even quicker
    float flash_size() const;                         // metres

private:
    WeaponKind kind_;
    Mat4 moved_;
    float slide_back_ = 0;
    float pump_back_ = 0;
    float turned_ = 0;
    float flash_ = 0;
    float wrist_ = 0;
};

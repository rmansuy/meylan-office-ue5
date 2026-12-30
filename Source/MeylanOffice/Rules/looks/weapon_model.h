#pragma once

#include "core/mat4.h"
#include "game/game.h"

// How the pistol and the two hands that hold it are placed, from the eyes, which look towards -Z.
class WeaponModel {
public:
    explicit WeaponModel(const Game& game);

    static Vec3 rest();  // the top of the grip when nothing moves

    const Mat4& moved() const { return moved_; }  // from the place at rest to the place now
    float slide_back() const { return slide_back_; }  // 1 when the shot leaves, then quickly 0
    float flash() const { return flash_; }            // the same, even quicker

private:
    Mat4 moved_;
    float slide_back_ = 0;
    float flash_ = 0;
};

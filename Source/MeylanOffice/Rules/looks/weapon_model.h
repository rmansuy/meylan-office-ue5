#pragma once

#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/game.h"

// The look of the pistol and of the two hands that hold it: boxes, placed from the eyes, which
// look towards -Z.
class WeaponModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
    };

    explicit WeaponModel(const Game& game);

    const std::vector<Part>& parts() const { return parts_; }
    float flash() const { return flash_; }  // 1 when the shot leaves, then quickly 0
    Vec3 muzzle() const { return muzzle_; }  // from the eyes

private:
    void add_pistol(float slide_back);
    void add_hands();
    void add_arm(Vec3 wrist, float turn, float drop);
    void add_flash(int shot);
    Part& part(const Mat4& in_hand);  // placed from the top of the grip

    Mat4 hand_;
    std::vector<Part> parts_;
    float flash_ = 0;
    Vec3 muzzle_;
};

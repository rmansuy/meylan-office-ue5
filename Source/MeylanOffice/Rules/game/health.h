#pragma once

#include "core/vec3.h"

// The health of the player: out of 100, it comes back little by little when nobody hits them for a while.
class Health {
public:
    static constexpr float kFull = 100;

    void update(float dt);
    void hurt(int damage, Vec3 from);

    float left() const { return left_; }
    bool down() const { return left_ <= 0; }
    float pain() const { return pain_; }  // 1 just after a wound, then down to 0
    Vec3 from() const { return from_; }   // where the last shot came from
    int wounds() const { return wounds_; }  // since the beginning

private:
    float left_ = kFull;
    float pain_ = 0;
    float calm_ = 0;  // seconds since the last wound
    Vec3 from_;
    int wounds_ = 0;
};

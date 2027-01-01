#pragma once

#include "core/vec3.h"

// Somebody whose place is only known from time to time: they go smoothly from one to the next.
class Glide {
public:
    Glide() = default;
    Glide(Vec3 from, float from_yaw, Vec3 to, float to_yaw);

    // part: 0 at the beginning, 1 when they should be there; a little more when the next place is late.
    Vec3 place(float part) const { return from_ + (to_ - from_) * part; }
    float yaw(float part) const { return from_yaw_ + turn_ * part; }

private:
    Vec3 from_, to_;
    float from_yaw_ = 0, turn_ = 0;
};

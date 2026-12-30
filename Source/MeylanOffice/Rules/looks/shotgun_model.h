#pragma once

#include <vector>

#include "core/mat4.h"
#include "game/box.h"

// The look of the shotgun: tubes and round blocks of steel and wood, around the top of its grip,
// looking towards -Z.
class ShotgunModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
    };

    explicit ShotgunModel(float pump_back);  // 0 in front, 1 pulled

    static Vec3 muzzle();

    const std::vector<Part>& parts() const { return parts_; }

private:
    std::vector<Part> parts_;
};

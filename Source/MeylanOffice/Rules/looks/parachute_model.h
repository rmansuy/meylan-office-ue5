#pragma once

#include <vector>

#include "core/mat4.h"
#include "game/arrival.h"
#include "game/box.h"

// The look of the parachute of the player: strips in an arc, and the lines that hold them.
class ParachuteModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
    };

    ParachuteModel(const Arrival& arrival, Vec3 feet);  // nothing while it is folded

    const std::vector<Part>& parts() const { return parts_; }

private:
    std::vector<Part> parts_;
};

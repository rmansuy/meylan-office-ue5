#pragma once

#include <vector>

#include "core/mat4.h"
#include "game/box.h"

// The look of the machine gun: six long barrels that turn together in front of a big motor, and a
// drum of cartridges. Around the top of its grip, looking towards -Z.
class MachineGunModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
    };

    explicit MachineGunModel(float turned);  // the barrels, in radians

    static Vec3 muzzle();

    const std::vector<Part>& parts() const { return parts_; }

private:
    std::vector<Part> parts_;
};

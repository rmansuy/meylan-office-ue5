#pragma once

#include <vector>

#include "core/mat4.h"
#include "game/arrival.h"
#include "game/box.h"
#include "game/truck.h"

// The look of what brings the characters: the truck of the hackers, the helicopter and the
// parachute of the player. Boxes and cylinders, in parts that move on their own.
class VehicleModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
    };

    static VehicleModel truck(const Truck& truck);
    static VehicleModel helicopter(const Arrival& arrival);
    static VehicleModel parachute(const Arrival& arrival, Vec3 feet);

    const std::vector<Part>& parts() const { return parts_; }

private:
    std::vector<Part> parts_;
};

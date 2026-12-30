#pragma once

#include <memory>
#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/level.h"
#include "game/truck.h"

// The look of the truck of the hackers: a delivery truck with a cab, a box, two doors at the back
// and wheels that turn. The shapes never change, only their places.
class TruckModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
        std::shared_ptr<const std::vector<ModelVertex>> triangles;
    };

    explicit TruckModel(const Truck& truck);

    const std::vector<Part>& parts() const { return parts_; }

private:
    std::vector<Part> parts_;
};

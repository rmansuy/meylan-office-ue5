#pragma once

#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/truck.h"
#include "looks/mesh_part.h"

// The look of the truck of the hackers: a delivery truck with two doors at the back and wheels that
// turn, and what they painted on it.
class TruckModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
    };

    explicit TruckModel(const Truck& truck);  // nothing while it is away

    const std::vector<MeshPart>& meshes() const { return meshes_; }
    const std::vector<Part>& parts() const { return parts_; }  // the paintings and the lights

private:
    std::vector<MeshPart> meshes_;
    std::vector<Part> parts_;
};

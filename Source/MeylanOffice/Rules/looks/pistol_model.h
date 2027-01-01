#pragma once

#include <vector>

#include "looks/mesh_part.h"

// The look of the pistol, around the top of its grip, looking towards -Z.
class PistolModel {
public:
    explicit PistolModel(float slide_back);  // 0 closed, 1 open

    static Vec3 muzzle();

    const std::vector<MeshPart>& parts() const { return parts_; }

private:
    std::vector<MeshPart> parts_;
};

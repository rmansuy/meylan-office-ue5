#pragma once

#include <vector>

#include "looks/mesh_part.h"

// The look of the shotgun, around the top of its grip, looking towards -Z.
class ShotgunModel {
public:
    explicit ShotgunModel(float pump_back);  // 0 in front, 1 pulled

    static Vec3 muzzle();

    const std::vector<MeshPart>& parts() const { return parts_; }

private:
    std::vector<MeshPart> parts_;
};

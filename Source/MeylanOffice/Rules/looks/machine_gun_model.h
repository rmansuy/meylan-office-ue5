#pragma once

#include <vector>

#include "looks/mesh_part.h"

// The look of the machine gun: six long barrels that turn together in front of a big motor. Around the
// top of its back handle, looking towards -Z: the left hand holds the one in front.
class MachineGunModel {
public:
    explicit MachineGunModel(float turned);  // the barrels, in radians

    static Vec3 muzzle();

    const std::vector<MeshPart>& parts() const { return parts_; }

private:
    std::vector<MeshPart> parts_;
};

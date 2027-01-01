#pragma once

#include <vector>

#include "game/grenades.h"
#include "looks/mesh_part.h"

// The look of the grenades that the player has thrown.
class GrenadeModel {
public:
    explicit GrenadeModel(const Grenades& grenades);

    const std::vector<MeshPart>& parts() const { return parts_; }

private:
    std::vector<MeshPart> parts_;
};

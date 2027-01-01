#pragma once

#include <vector>

#include "game/grenades.h"
#include "game/pickups.h"
#include "looks/mesh_part.h"

// The look of what the player may take, where it waits.
class PickupModel {
public:
    explicit PickupModel(const Pickups& pickups);

    const std::vector<MeshPart>& parts() const { return parts_; }

private:
    std::vector<MeshPart> parts_;
};

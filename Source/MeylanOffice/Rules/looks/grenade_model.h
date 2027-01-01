#pragma once

#include <memory>
#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/grenades.h"
#include "game/level.h"

// The look of the grenades that the player has thrown.
class GrenadeModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
        std::shared_ptr<const std::vector<ModelVertex>> triangles;
    };

    explicit GrenadeModel(const Grenades& grenades);

    const std::vector<Part>& parts() const { return parts_; }

private:
    std::vector<Part> parts_;
};

#pragma once

#include <memory>
#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/level.h"

// What moves in the sky around the building: birds, and people under paragliders. They leave before the night.
class SkyLife {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
        std::shared_ptr<const std::vector<ModelVertex>> triangles;
    };

    SkyLife(float seconds, float night);

    const std::vector<Part>& parts() const { return parts_; }

    static constexpr int kBirds = 11, kGliders = 3;

private:
    std::vector<Part> parts_;
};

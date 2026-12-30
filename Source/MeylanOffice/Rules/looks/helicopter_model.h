#pragma once

#include <memory>
#include <vector>

#include "core/mat4.h"
#include "game/arrival.h"
#include "game/box.h"
#include "game/level.h"

// The look of the helicopter that brings the player: a round cabin, a thin tail, two rotors and skids.
class HelicopterModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
        std::shared_ptr<const std::vector<ModelVertex>> triangles;
    };

    explicit HelicopterModel(const Arrival& arrival);

    const std::vector<Part>& parts() const { return parts_; }

private:
    std::vector<Part> parts_;
};

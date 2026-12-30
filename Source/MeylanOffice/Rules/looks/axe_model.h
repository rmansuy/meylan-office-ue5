#pragma once

#include <memory>
#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/level.h"

// The look of a fire axe, around the place where the right hand holds it: the handle goes up (+y), the
// blade looks towards -Z.
class AxeModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
        std::shared_ptr<const std::vector<ModelVertex>> triangles;
    };
    enum class Owner { Player, Lolo };  // a red one, a blue one

    explicit AxeModel(Owner owner, const Mat4& placement = translation({}));
    // Waiting for somebody, against the wall behind it.
    static AxeModel leaning(Owner owner, const AxePlace& place);

    const std::vector<Part>& parts() const { return parts_; }

private:
    std::vector<Part> parts_;
};

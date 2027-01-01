#pragma once

#include <vector>

#include "game/level.h"
#include "looks/mesh_part.h"

// The look of a fire axe, around the place where the right hand holds it: the handle goes up (+y), the
// blade looks towards -Z.
class AxeModel {
public:
    enum class Owner { Player, Lolo };  // a red one, a blue one

    explicit AxeModel(Owner owner, const Mat4& placement = translation({}));
    // Waiting for somebody, against the wall behind it.
    static AxeModel leaning(Owner owner, const AxePlace& place);

    const std::vector<MeshPart>& parts() const { return parts_; }

private:
    std::vector<MeshPart> parts_;
};

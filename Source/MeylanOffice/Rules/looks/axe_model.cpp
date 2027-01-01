#include "looks/axe_model.h"

namespace {

constexpr float kBottom = -0.17f;  // height of the end of the handle
constexpr float kLeaning = 0.2f;   // radians

}  // namespace

AxeModel::AxeModel(Owner owner, const Mat4& placement) : parts_{{placement, owner == Owner::Lolo ? "Arsenal/axe_blue/SM_axe_blue" : "Arsenal/axe/SM_axe"}} {}

AxeModel AxeModel::leaning(Owner owner, const AxePlace& place) {
    constexpr float kAside = 1.5707963f;  // the blade along the wall
    return AxeModel(owner, translation(place.base) * rotation_y(place.yaw) * rotation_x(kLeaning) * translation({0, 0.02f - kBottom, 0}) * rotation_y(kAside));
}

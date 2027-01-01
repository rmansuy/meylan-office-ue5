#include "looks/machine_gun_model.h"

namespace {

constexpr float kAxis = -0.179f;  // height of the middle of the barrels

}  // namespace

MachineGunModel::MachineGunModel(float turned)
    : parts_{{translation({0, 0, 0}), "Arsenal/minigun/SM_body"}, {translation({0, kAxis, 0}) * rotation_z(turned), "Arsenal/minigun/SM_barrels"}} {}

Vec3 MachineGunModel::muzzle() { return {0, kAxis, -0.90f}; }

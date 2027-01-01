#include "looks/shotgun_model.h"

namespace {

constexpr float kPumpWay = 0.085f;  // metres

}  // namespace

ShotgunModel::ShotgunModel(float pump_back)
    : parts_{{translation({0, 0, 0}), "Arsenal/shotgun/SM_body"}, {translation({0, 0, kPumpWay * pump_back}), "Arsenal/shotgun/SM_pump"}} {}

Vec3 ShotgunModel::muzzle() { return {0, 0.062f, -0.67f}; }

#include "looks/pistol_model.h"

namespace {

constexpr float kSlideWay = 0.036f;  // metres

}  // namespace

PistolModel::PistolModel(float slide_back)
    : parts_{{translation({0, 0, 0}), "Arsenal/pistol/SM_frame"}, {translation({0, 0, kSlideWay * slide_back}), "Arsenal/pistol/SM_slide"}} {}

Vec3 PistolModel::muzzle() { return {0, 0.050f, -0.235f}; }

#include "looks/weapon_model.h"

#include <algorithm>

namespace {

constexpr Vec3 kRest{0.125f, -0.135f, -0.42f};
constexpr float kFlashPart = 0.3f;  // of the time between two shots

}  // namespace

WeaponModel::WeaponModel(const Game& game) {
    const WeaponMotion& motion = game.weapon();
    const float recoil = game.recoil(), kick = recoil * recoil;
    const Vec3 at = kRest + Vec3{motion.swing_x() - motion.late_turn() * 0.15f,
                                 motion.swing_y() - motion.late_look() * 0.15f + 0.012f * kick, 0.055f * kick};
    moved_ = translation(at) * rotation_y(-motion.late_turn() - motion.swing_x() * 0.8f) *
             rotation_x(0.16f * kick - motion.late_look()) * translation(kRest * -1.0f);
    slide_back_ = std::clamp(recoil * 2 - 1, 0.0f, 1.0f);
    flash_ = std::max(0.0f, (recoil - (1 - kFlashPart)) / kFlashPart);
}

Vec3 WeaponModel::rest() { return kRest; }

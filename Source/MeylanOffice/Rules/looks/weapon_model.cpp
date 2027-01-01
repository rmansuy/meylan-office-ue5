#include "looks/weapon_model.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

constexpr float kFlashPart = 0.3f;  // of the recoil
constexpr Vec3 kLowered{0.02f, -0.34f, 0.06f};
constexpr float kTilted = -0.75f;  // radians, when it is lowered

// Of the axe: how much it is raised (+1) or down (-1) at each moment of the blow.
float raised(float swing, float blow) {
    const auto ease = [](float t) { return t * t * (3 - 2 * t); };
    if (swing <= 0) return 0;
    if (swing < blow * 0.6f) return ease(swing / (blow * 0.6f));
    if (swing < blow * 1.3f) return 1 - 2 * ease((swing - blow * 0.6f) / (blow * 0.7f));
    return -1 + ease((swing - blow * 1.3f) / (1 - blow * 1.3f));
}

}  // namespace

WeaponModel::WeaponModel(const Game& game) : kind_(game.arsenal().kind()) {
    const WeaponMotion& motion = game.weapon();
    const Arsenal& arsenal = game.arsenal();
    const float recoil = arsenal.recoil(), kick = recoil * recoil * arsenal.spec().kick;
    const float low = arsenal.lowered() * arsenal.lowered() * (3 - 2 * arsenal.lowered());
    const Vec3 rest = WeaponModel::rest(kind_);
    if (arsenal.spec().pump && arsenal.reloading()) {
        const float done = std::clamp((arsenal.reloaded() - 0.25f) / 0.6f, 0.0f, 1.0f);
        pump_back_ = std::sin(done * std::numbers::pi_v<float>);
    }
    const Vec3 at = rest + kLowered * low +
                    Vec3{motion.swing_x() - motion.late_turn() * 0.15f,
                         motion.swing_y() - motion.late_look() * 0.15f + 0.012f * kick, 0.055f * kick + 0.02f * pump_back_};
    moved_ = translation(at) * rotation_y(-motion.late_turn() - motion.swing_x() * 0.8f) *
             rotation_x(0.16f * std::min(kick, 1.5f) - motion.late_look() + kTilted * low) * translation(rest * -1.0f);
    if (arsenal.spec().reach > 0) {
        const float up = raised(arsenal.swing(), arsenal.spec().strike / arsenal.spec().between_shots);
        const float high = std::max(up, 0.0f), down = std::max(-up, 0.0f);
        moved_ = translation(Vec3{0.05f, 0.05f, 0.03f} * high + Vec3{-0.09f, -0.03f, -0.08f} * down) * moved_ * translation(rest) * rotation_y(-0.20f * high + 0.22f * down) *
                 rotation_x(0.30f * high - 0.22f * down) * translation(rest * -1.0f);
        wrist_ = 1.15f * down - 0.45f * high;
        return;  // no fire
    }
    turned_ = arsenal.turned();
    slide_back_ = std::clamp(recoil * 2 - 1, 0.0f, 1.0f);
    flash_ = std::max(0.0f, (recoil - (1 - kFlashPart)) / kFlashPart);
}

// The shotgun is against the shoulder, the machine gun at the hip.
Vec3 WeaponModel::rest(WeaponKind kind) {
    if (kind == WeaponKind::Pistol) return {0.125f, -0.135f, -0.42f};
    if (kind == WeaponKind::Shotgun) return {0.17f, -0.17f, -0.20f};
    if (kind == WeaponKind::Axe) return {0.12f, -0.23f, -0.44f};
    return {0.20f, -0.22f, -0.33f};
}

float WeaponModel::aside(WeaponKind kind) { return kind == WeaponKind::Shotgun ? 0.175f : kind == WeaponKind::MachineGun ? 0.21f : 0; }

float WeaponModel::flash_size() const { return kind_ == WeaponKind::Shotgun ? 0.55f : kind_ == WeaponKind::Pistol ? 0.34f : 0.46f; }

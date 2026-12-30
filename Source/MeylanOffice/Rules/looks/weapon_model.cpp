#include "looks/weapon_model.h"

#include <algorithm>

namespace {

// A plain color and no relief for each material.
struct Paint {
    Vec3 color;
    Surface surface;
};

constexpr Paint kMetal{{0.33f, 0.35f, 0.40f}, {0.42f, 0.6f}};
constexpr Paint kPlastic{{0.075f, 0.08f, 0.095f}, {0.65f, 0}};
constexpr Paint kAccent{{1.0f, 0.42f, 0.08f}, {0.45f, 0}};
constexpr Paint kSkin{{0.90f, 0.72f, 0.58f}, {0.75f, 0}};
constexpr Paint kFlash{{1.0f, 0.72f, 0.30f}, {1, 0, Relief::None, Glow::Flash}};

constexpr Vec3 kRest{0.125f, -0.128f, -0.50f};  // the top of the grip, from the eyes
constexpr Vec3 kMuzzle{0, 0.035f, -0.235f};     // from the top of the grip
constexpr float kGripLean = -0.22f;
constexpr float kFlashPart = 0.3f;  // of the time between two shots

// round: radius of the edges, 0 for sharp ones.
Box block(Vec3 center, Vec3 size, const Paint& paint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, paint.color, false, paint.surface};
    return round > 0 ? box.rounded(round) : box;
}

Box tube(Vec3 center, Vec3 size, const Paint& paint) {
    Box box = block(center, size, paint);
    box.shape = Shape::Cylinder;
    return box;
}

}  // namespace

WeaponModel::WeaponModel(const Game& game) {
    const WeaponMotion& motion = game.weapon();
    const float recoil = game.recoil(), kick = recoil * recoil;
    const Vec3 at = kRest + Vec3{motion.swing_x() - motion.late_turn() * 0.15f,
                                 motion.swing_y() - motion.late_look() * 0.15f + 0.012f * kick, 0.055f * kick};
    hand_ = translation(at) * rotation_y(-motion.late_turn() - motion.swing_x() * 0.8f) *
            rotation_x(0.16f * kick - motion.late_look());
    const Mat4 muzzle = hand_ * translation(kMuzzle);
    muzzle_ = {muzzle.m[12], muzzle.m[13], muzzle.m[14]};
    flash_ = std::max(0.0f, (recoil - (1 - kFlashPart)) / kFlashPart);

    add_pistol(std::clamp(recoil * 2 - 1, 0.0f, 1.0f));
    add_hands();
    if (flash_ > 0) add_flash(game.shots());
}

WeaponModel::Part& WeaponModel::part(const Mat4& in_hand) { return parts_.emplace_back(Part{hand_ * in_hand, {}}); }

void WeaponModel::add_pistol(float slide_back) {
    part(translation({0, 0, 0})).boxes = {
        tube({0, 0.035f, -0.205f}, {0.026f, 0.026f, 0.06f}, kMetal),        // barrel
        block({0, 0.001f, -0.065f}, {0.040f, 0.026f, 0.23f}, kPlastic, 0.006f),     // frame
        block({0, 0.002f, -0.135f}, {0.042f, 0.008f, 0.07f}, kAccent),      // stripe on both sides
        block({0, -0.030f, -0.080f}, {0.016f, 0.036f, 0.010f}, kPlastic),   // trigger guard
        block({0, -0.052f, -0.050f}, {0.016f, 0.008f, 0.070f}, kPlastic),
        block({0, -0.026f, -0.046f}, {0.010f, 0.028f, 0.010f}, kAccent),    // trigger
    };
    part(translation({0, 0, 0.045f * slide_back})).boxes = {
        block({0, 0.036f, -0.070f}, {0.046f, 0.044f, 0.25f}, kMetal, 0.008f),       // slide
        block({0.0235f, 0.044f, -0.075f}, {0.002f, 0.016f, 0.05f}, kPlastic),  // where the cases come out
        block({-0.014f, 0.064f, 0.042f}, {0.010f, 0.014f, 0.014f}, kPlastic),  // rear sight
        block({0.014f, 0.064f, 0.042f}, {0.010f, 0.014f, 0.014f}, kPlastic),
        block({0, 0.064f, -0.185f}, {0.008f, 0.014f, 0.014f}, kAccent),     // front sight
    };
    part(rotation_x(kGripLean)).boxes = {
        block({0, -0.068f, 0.020f}, {0.038f, 0.125f, 0.058f}, kPlastic, 0.012f),    // grip
        block({0, -0.146f, 0.020f}, {0.034f, 0.034f, 0.052f}, kMetal, 0.006f),      // magazine
        block({0, -0.168f, 0.018f}, {0.042f, 0.012f, 0.064f}, kAccent),     // its base
    };
}

void WeaponModel::add_hands() {
    Part& fingers = part(rotation_x(kGripLean));
    // Right hand: the palm on the right, the thumb on the left, three fingers around the grip, one on the frame.
    fingers.boxes = {
        block({0.033f, -0.058f, 0.028f}, {0.028f, 0.088f, 0.066f}, kSkin, 0.012f),
        block({0.006f, -0.032f, 0.060f}, {0.056f, 0.044f, 0.024f}, kSkin, 0.010f),
        block({-0.029f, -0.018f, 0.020f}, {0.020f, 0.020f, 0.064f}, kSkin, 0.009f),
        block({0.031f, -0.004f, -0.034f}, {0.018f, 0.018f, 0.072f}, kSkin, 0.008f),
        // Left hand: over the fingers of the right one.
        block({-0.036f, -0.076f, 0.012f}, {0.032f, 0.084f, 0.070f}, kSkin, 0.013f),
        block({-0.031f, -0.016f, -0.046f}, {0.020f, 0.020f, 0.060f}, kSkin, 0.009f),
    };
    for (int i = 0; i < 3; ++i) {
        const float y = -0.044f - 0.026f * static_cast<float>(i);
        fingers.boxes.push_back(block({0.008f, y, -0.020f}, {0.060f, 0.022f, 0.024f}, kSkin, 0.010f));
        fingers.boxes.push_back(block({-0.004f, y - 0.006f, -0.042f}, {0.078f, 0.022f, 0.022f}, kSkin, 0.010f));
    }
    add_arm({0.036f, -0.068f, 0.050f}, -0.22f, 0.42f);
    add_arm({-0.046f, -0.086f, 0.036f}, 0.55f, 0.46f);
}

// From the wrist back to the elbow, out of the picture.
void WeaponModel::add_arm(Vec3 wrist, float turn, float drop) {
    part(translation(wrist) * rotation_y(turn) * rotation_x(drop)).boxes = {
        block({0, 0, 0.025f}, {0.054f, 0.058f, 0.07f}, kSkin, 0.022f),
        block({0, 0, 0.066f}, {0.080f, 0.084f, 0.016f}, kAccent, 0.007f),  // cuff
        block({0, 0, 0.270f}, {0.076f, 0.080f, 0.40f}, kPlastic, 0.032f),
    };
}

// A star of blocks, never twice the same.
void WeaponModel::add_flash(int shot) {
    const float size = 0.6f + 0.4f * flash_;
    const float wide = (shot % 2 == 0 ? 0.13f : 0.09f) * size, high = (shot % 2 == 0 ? 0.08f : 0.12f) * size;
    const float along = (shot % 3 == 0 ? 0.16f : 0.12f) * size;
    part(translation(kMuzzle)).boxes = {
        block({0, 0, -0.03f}, {0.05f * size, 0.05f * size, 0.06f}, kFlash),
        block({0, 0, -along / 2}, {0.026f, 0.026f, along}, kFlash),
        block({0, 0, -0.03f}, {wide, 0.018f, 0.024f}, kFlash),
        block({0, 0, -0.03f}, {0.018f, high, 0.024f}, kFlash),
    };
}

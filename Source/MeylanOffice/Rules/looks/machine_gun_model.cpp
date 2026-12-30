#include "looks/machine_gun_model.h"

#include <cmath>
#include <numbers>

namespace {

struct Paint {
    Vec3 color;
    Surface surface;
};

constexpr Paint kSteel{{0.46f, 0.47f, 0.50f}, {0.34f, 0.75f}};
constexpr Paint kDark{{0.17f, 0.175f, 0.19f}, {0.5f, 0.5f}};
constexpr Paint kHole{{0.01f, 0.01f, 0.01f}, {0.9f, 0}};
constexpr Paint kGreen{{0.25f, 0.29f, 0.18f}, {0.55f, 0.2f}};
constexpr Paint kBrass{{0.85f, 0.60f, 0.22f}, {0.3f, 0.9f}};
constexpr Paint kYellow{{0.90f, 0.62f, 0.08f}, {0.5f, 0}};

constexpr float kAxis = 0.115f;  // height of the middle of the barrels
constexpr int kBarrels = 6;
constexpr float kAround = 0.046f;  // from the axis to each barrel
constexpr float kFront = -0.34f, kEnd = -0.98f;

Box block(Vec3 center, Vec3 size, const Paint& paint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, paint.color, false, paint.surface};
    return round > 0 ? box.rounded(round) : box;
}

Box tube(float x, float y, float from, float to, float wide, const Paint& paint) {
    Box box = block({x, y, (from + to) / 2}, {wide, wide, from - to}, paint);
    box.shape = Shape::Cylinder;
    return box;
}

}  // namespace

MachineGunModel::MachineGunModel(float turned) {
    // What does not move: the motor, its handle, the grip and the drum.
    std::vector<Box> body = {
        tube(0, kAxis, 0.10f, -0.24f, 0.150f, kDark),
        tube(0, kAxis, -0.02f, -0.05f, 0.160f, kSteel),
        tube(0, kAxis, -0.19f, -0.21f, 0.162f, kYellow),
        tube(0, kAxis, -0.24f, kFront, 0.128f, kSteel),
        tube(0, kAxis, 0.15f, 0.10f, 0.110f, kSteel),
        block({0, 0.026f, -0.10f}, {0.060f, 0.050f, 0.26f}, kDark, 0.012f),
        block({0, 0.026f, -0.285f}, {0.050f, 0.032f, 0.12f}, kDark, 0.012f),  // held by the left hand
        tube(0.135f, 0.045f, 0.03f, -0.15f, 0.170f, kGreen),                  // drum, on the right
        tube(0.135f, 0.045f, 0.035f, 0.025f, 0.120f, kSteel),
    };
    for (int i = 0; i < 6; ++i)  // the belt, from the drum to the motor
        body.push_back(tube(0.118f - 0.011f * static_cast<float>(i), 0.137f + 0.004f * static_cast<float>(i), -0.03f, -0.10f, 0.012f, kBrass));
    parts_.push_back({translation({0, 0, 0}), body});
    parts_.push_back({rotation_x(-0.32f), {block({0, -0.030f, 0.018f}, {0.038f, 0.125f, 0.050f}, kDark, 0.016f)}});  // grip

    std::vector<Box> barrels = {tube(0, 0, kFront, kEnd + 0.10f, 0.030f, kDark)};
    for (int i = 0; i < kBarrels; ++i) {
        const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(i) / kBarrels;
        const float x = kAround * std::cos(angle), y = kAround * std::sin(angle);
        barrels.push_back(tube(x, y, kFront, kEnd, 0.030f, kSteel));
        barrels.push_back(tube(x, y, kEnd + 0.001f, kEnd - 0.002f, 0.018f, kHole));
    }
    for (const float at : {-0.40f, -0.66f, -0.90f}) barrels.push_back(tube(0, 0, at, at - 0.022f, 0.132f, kDark));
    parts_.push_back({translation({0, kAxis, 0}) * rotation_z(turned), barrels});
}

Vec3 MachineGunModel::muzzle() { return {0, kAxis, kEnd}; }

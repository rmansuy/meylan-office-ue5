#include "looks/vehicle_model.h"

#include <cmath>

namespace {

constexpr Vec3 kDarkGrey{0.16f, 0.17f, 0.19f};
constexpr Vec3 kTyre{0.04f, 0.04f, 0.045f};
constexpr Vec3 kRim{0.55f, 0.57f, 0.60f};
constexpr Vec3 kGlass{0.16f, 0.22f, 0.28f};
constexpr Vec3 kWhite{0.95f, 0.95f, 0.90f};
constexpr Vec3 kNavy{0.10f, 0.20f, 0.36f};
constexpr Vec3 kOrange{1.00f, 0.45f, 0.08f};
constexpr Surface kPaint{0.35f, 0.1f};
constexpr Surface kShiny{0.10f, 0};
constexpr Surface kFabric{0.9f, 0};


Box block(Vec3 center, Vec3 size, Vec3 color, Surface surface = kPaint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, color, false, surface};
    return round > 0 ? box.rounded(round) : box;
}

Box shaped(Shape shape, Vec3 center, Vec3 size, Vec3 color, Surface surface = kPaint) {
    Box box = block(center, size, color, surface);
    box.shape = shape;
    return box;
}

}  // namespace

VehicleModel VehicleModel::helicopter(const Arrival& arrival) {
    VehicleModel model;
    // Leaning forwards to speed up.
    const Mat4 place = translation(arrival.helicopter()) * rotation_y(arrival.yaw()) * rotation_x(-0.06f);
    std::vector<Box> body = {
        block({0, 0, 0}, {1.7f, 1.6f, 3.2f}, kNavy, kPaint, 0.45f),
        block({0, 0.12f, -1.10f}, {1.50f, 1.00f, 1.20f}, kGlass, kShiny, 0.35f),
        block({0, 0.88f, 0.25f}, {0.80f, 0.40f, 1.70f}, kNavy, kPaint, 0.15f),
        block({0, 0.32f, 3.30f}, {0.38f, 0.42f, 3.9f}, kNavy, kPaint, 0.15f),
        block({0, 0.85f, 5.10f}, {0.10f, 1.30f, 0.60f}, kOrange, kPaint, 0.04f),
        block({0, 0.40f, 4.60f}, {1.50f, 0.06f, 0.40f}, kNavy),
        block({0, -0.12f, 0.35f}, {1.74f, 0.16f, 1.90f}, kOrange, kPaint, 0.02f),
        shaped(Shape::Cylinder, {0, 1.22f, 0.10f}, {0.14f, 0.40f, 0.14f}, kRim),
    };
    for (float side : {-1.0f, 1.0f}) {
        body.push_back(shaped(Shape::Cylinder, {side * 1.15f, -1.27f, 0}, {0.09f, 0.09f, 3.2f}, kRim));  // skid
        for (float z : {-0.9f, 0.9f}) {
            body.push_back(block({side * 0.98f, -0.98f, z}, {0.07f, 0.56f, 0.07f}, kRim));
            body.push_back(block({side * 0.80f, -0.72f, z}, {0.42f, 0.07f, 0.07f}, kRim));
        }
    }
    model.parts_.push_back({place, body});
    const Mat4 mast = place * translation({0, 1.45f, 0.10f}) * rotation_y(arrival.rotor());
    model.parts_.push_back({mast, {block({0, 0, 0}, {9.6f, 0.04f, 0.26f}, kTyre), block({0, 0, 0}, {0.26f, 0.04f, 9.6f}, kTyre)}});
    const Mat4 tail = place * translation({0.14f, 1.10f, 5.15f}) * rotation_x(arrival.rotor() * 1.7f);
    model.parts_.push_back({tail, {block({0, 0, 0}, {0.03f, 1.30f, 0.12f}, kTyre)}});
    return model;
}

VehicleModel VehicleModel::parachute(const Arrival& arrival, Vec3 feet) {
    VehicleModel model;
    const float open = arrival.canopy();
    if (open <= 0) return model;
    // Once on the ground, it falls behind the player.
    const bool down = !arrival.flying();
    const float wide = down ? 1 : 0.25f + 0.75f * open;
    const Mat4 place = translation(feet) * rotation_y(arrival.yaw()) *
                       translation(down ? Vec3{0, 0, 3.0f * (1 - open)} : Vec3{}) * scaling(wide, down ? open : 0.6f + 0.4f * open, wide);
    // Nine strips in an arc from left to right, each one tilted.
    constexpr int kStrips = 9;
    constexpr float kRadius = 5.2f, kSpread = 0.17f;
    std::vector<Box> lines;
    for (int i = 0; i < kStrips; ++i) {
        const float angle = (static_cast<float>(i) - (kStrips - 1) / 2.0f) * kSpread;
        const Vec3 at{std::sin(angle) * kRadius, 1.4f + std::cos(angle) * kRadius, -0.2f};
        const float c = std::cos(angle), s = std::sin(angle);
        const Mat4 tilt{{c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0, at.x, at.y, at.z, 1}};
        model.parts_.push_back({place * tilt, {block({0, 0, 0}, {kRadius * kSpread * 1.03f, 0.22f, 2.4f},
                                                     i % 2 ? kWhite : kOrange, kFabric, 0.09f)}});
        if (i % 2) continue;
        // The lines, from the shoulders.
        const Mat4 pull{{c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0, 0, 1.4f, 0, 1}};
        for (float z : {-0.9f, 0.6f}) {
            const float lean = z / kRadius;
            model.parts_.push_back({place * pull * rotation_x(lean), {block({0, kRadius * 0.62f, 0}, {0.012f, kRadius * 0.72f, 0.012f}, kDarkGrey, kFabric)}});
        }
    }
    return model;
}

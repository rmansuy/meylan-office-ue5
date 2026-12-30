#include "looks/vehicle_model.h"

#include <cmath>

namespace {

constexpr Vec3 kBlack{0.07f, 0.075f, 0.09f};
constexpr Vec3 kDarkGrey{0.16f, 0.17f, 0.19f};
constexpr Vec3 kTyre{0.04f, 0.04f, 0.045f};
constexpr Vec3 kRim{0.55f, 0.57f, 0.60f};
constexpr Vec3 kGlass{0.16f, 0.22f, 0.28f};
constexpr Vec3 kGreen{0.25f, 1.00f, 0.35f};  // the hackers' color
constexpr Vec3 kWhite{0.95f, 0.95f, 0.90f};
constexpr Vec3 kRed{0.80f, 0.06f, 0.05f};
constexpr Vec3 kNavy{0.10f, 0.20f, 0.36f};
constexpr Vec3 kOrange{1.00f, 0.45f, 0.08f};
constexpr Surface kPaint{0.35f, 0.1f};
constexpr Surface kShiny{0.10f, 0};
constexpr Surface kFabric{0.9f, 0};

constexpr float kFloor = 0.75f;  // of the back of the truck
constexpr float kDoorOpen = 1.9f;  // radians
constexpr float kWheel = 0.84f;

Box block(Vec3 center, Vec3 size, Vec3 color, Surface surface = kPaint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, color, false, surface};
    return round > 0 ? box.rounded(round) : box;
}

Box shaped(Shape shape, Vec3 center, Vec3 size, Vec3 color, Surface surface = kPaint) {
    Box box = block(center, size, color, surface);
    box.shape = shape;
    return box;
}

// The cylinders lie along the side that gives them a round section: here, from left to right.
void add_wheel(std::vector<Box>& boxes, Vec3 center) {
    boxes.push_back(shaped(Shape::Cylinder, center, {0.28f, kWheel, kWheel}, kTyre, kFabric));
    boxes.push_back(shaped(Shape::Cylinder, center, {0.30f, kWheel * 0.5f, kWheel * 0.5f}, kRim));
}

}  // namespace

VehicleModel VehicleModel::truck(const Truck& truck) {
    VehicleModel model;
    const Mat4 place = translation(truck.place()) * rotation_y(truck.yaw());
    std::vector<Box> body = {
        // The cab, at the front.
        block({0, 1.05f, -2.25f}, {2.0f, 1.0f, 1.5f}, kDarkGrey, kPaint, 0.12f),
        block({0, 1.85f, -2.15f}, {1.9f, 0.9f, 1.25f}, kDarkGrey, kPaint, 0.18f),
        block({0, 1.85f, -2.75f}, {1.62f, 0.58f, 0.10f}, kGlass, kShiny, 0.04f),
        block({0, 1.85f, -2.25f}, {1.93f, 0.50f, 0.70f}, kGlass, kShiny, 0.04f),
        block({0, 0.62f, -2.96f}, {2.05f, 0.26f, 0.12f}, kBlack, kPaint, 0.05f),
        block({0, 0.98f, -2.99f}, {1.10f, 0.26f, 0.04f}, kBlack),
        // The box behind it, empty.
        block({0, 0.55f, 0.60f}, {1.0f, 0.24f, 4.5f}, kBlack),
        block({0, kFloor - 0.05f, 0.75f}, {2.1f, 0.10f, 4.4f}, kBlack),
        block({0, 2.66f, 0.75f}, {2.1f, 0.08f, 4.4f}, kBlack),
        block({-1.02f, 1.68f, 0.75f}, {0.06f, 1.90f, 4.4f}, kBlack),
        block({1.02f, 1.68f, 0.75f}, {0.06f, 1.90f, 4.4f}, kBlack),
        block({0, 1.68f, -1.42f}, {2.0f, 1.90f, 0.06f}, kBlack),
        block({0, 0.38f, 2.90f}, {1.9f, 0.12f, 0.12f}, kDarkGrey, kPaint, 0.04f),
    };
    for (float side : {-1.0f, 1.0f}) {
        for (float z : {-1.85f, 1.65f}) add_wheel(body, {side * 0.90f, kWheel / 2, z});
        body.push_back(block({side * 0.78f, 0.98f, -3.0f}, {0.30f, 0.18f, 0.04f}, kWhite, kShiny, 0.015f));
        body.push_back(block({side * 0.90f, 0.62f, 2.97f}, {0.16f, 0.12f, 0.04f}, kRed, kShiny));
        body.push_back(block({side * 1.10f, 1.75f, -2.72f}, {0.18f, 0.34f, 0.08f}, kBlack, kPaint, 0.03f));  // mirror
        // On each side, the prompt of a terminal: ">_", read from the outside.
        const float x = side * 1.055f, back = side > 0 ? 1.0f : -1.0f;
        constexpr float kDot = 0.16f;
        for (int i = 0; i < 5; ++i) {
            const float along = static_cast<float>(i < 3 ? i : 4 - i), up = 2.12f - static_cast<float>(i) * kDot;
            body.push_back(block({x, up, 0.75f + back * (0.45f - along * kDot)}, {0.02f, kDot, kDot}, kGreen));
        }
        body.push_back(block({x, 2.12f - 4 * kDot, 0.75f - back * 0.25f}, {0.02f, 0.10f, 0.52f}, kGreen));
    }
    model.parts_.push_back({place, body});
    for (float side : {-1.0f, 1.0f}) {
        const Mat4 hinge = place * translation({side * 1.02f, 0, 2.95f}) * rotation_y(-side * kDoorOpen * truck.doors());
        model.parts_.push_back({hinge, {block({-side * 0.505f, 1.70f, 0.02f}, {1.0f, 1.92f, 0.05f}, kDarkGrey),
                                        block({-side * 0.90f, 1.55f, 0.06f}, {0.05f, 0.80f, 0.04f}, kRim)}});
    }
    return model;
}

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

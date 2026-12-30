#include "looks/truck_model.h"

#include <cmath>

#include "looks/sculpture.h"

namespace {

using Paint = Sculpture::Paint;
using Point = Sculpture::Point;
using Triangles = std::shared_ptr<const std::vector<ModelVertex>>;

constexpr Paint kPaint{{0.13f, 0.14f, 0.16f}, {0.28f, 0.35f}};
constexpr Paint kBoxPaint{{0.10f, 0.105f, 0.12f}, {0.45f, 0.1f}};
constexpr Paint kGlass{{0.05f, 0.07f, 0.085f}, {0.06f, 0.3f}};
constexpr Paint kPlastic{{0.07f, 0.07f, 0.075f}, {0.65f, 0}};
constexpr Paint kRubber{{0.055f, 0.055f, 0.058f}, {0.88f, 0}};
constexpr Paint kAluminium{{0.62f, 0.64f, 0.67f}, {0.35f, 0.85f}};
constexpr Paint kSteel{{0.30f, 0.31f, 0.33f}, {0.45f, 0.8f}};
constexpr Paint kChrome{{0.80f, 0.82f, 0.85f}, {0.16f, 0.95f}};
constexpr Paint kInside{{0.42f, 0.43f, 0.45f}, {0.6f, 0.1f}};
constexpr Paint kFloorWood{{0.36f, 0.25f, 0.16f}, {0.7f, 0, Relief::Wood}};
constexpr Paint kGreen{{0.25f, 1.00f, 0.35f}, {0.5f, 0}};
constexpr Paint kHeadlight{{0.95f, 0.95f, 0.90f}, {0.08f, 0, Relief::None, Glow::Led}};
constexpr Paint kOrange{{1.00f, 0.42f, 0.05f}, {0.15f, 0}};
constexpr Paint kRed{{0.75f, 0.04f, 0.03f}, {0.15f, 0}};
constexpr Paint kPlate{{0.90f, 0.90f, 0.88f}, {0.5f, 0}};

constexpr float kDoorOpen = 1.9f;  // radians
constexpr float kWheel = 0.42f;    // radius
constexpr float kFront = -2.02f, kBack = 1.65f;  // the axles
constexpr float kBelt = 1.36f;     // the bottom of the windows
constexpr float kNarrower = 0.115f;  // the top of the cab leans inwards
constexpr float kFloor = 0.80f, kRoof = 2.68f, kSide = 1.03f, kBoxFront = -1.36f, kBoxBack = 2.93f;

Box block(Vec3 center, Vec3 size, const Paint& paint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, paint.color, false, paint.surface};
    return round > 0 ? box.rounded(round) : box;
}

// Along the longest side.
Box rod(Vec3 center, Vec3 size, const Paint& paint) {
    Box box = block(center, size, paint);
    box.shape = Shape::Cylinder;
    return box;
}

Triangles made(const Sculpture& sculpture) { return std::make_shared<const std::vector<ModelVertex>>(sculpture.triangles()); }

// The cab: a lower part with the arches of the wheels, and the windows above.
Triangles cab() {
    Sculpture shape;
    std::vector<Point> low{{-2.97f, 0.40f}, {-2.99f, 0.98f}, {-2.90f, 1.30f}, {-2.80f, kBelt + 0.02f}, {-1.44f, kBelt + 0.02f}, {-1.44f, 0.44f}};
    low = Sculpture::rounded(low, 2, 0.16f);
    low = Sculpture::rounded(low, 1, 0.20f);
    low = Sculpture::rounded(low, 0, 0.06f);
    for (const Point& p : Sculpture::arch({kFront, kWheel}, kWheel + 0.085f, true)) low.push_back(p);
    shape.extrude(low, 1.02f, 0, 0.045f, kPaint);

    std::vector<Point> high{{-2.80f, kBelt}, {-2.30f, 2.20f}, {-2.10f, 2.32f}, {-1.44f, 2.36f}, {-1.44f, kBelt}};
    high = Sculpture::rounded(high, 2, 0.16f);
    high = Sculpture::rounded(high, 1, 0.12f);
    shape.extrude(high, 0.985f, kNarrower, 0.055f, kPaint);

    // The windscreen, a hair in front of the paint: along is how far down the slope.
    const auto front = [](float up, float x) {
        const float t = (up - kBelt) / (2.20f - kBelt);
        return Vec3{x * (0.985f - kNarrower * (up - kBelt)), up + 0.004f, -2.80f + 0.50f * t - 0.007f};
    };
    shape.plate({front(1.40f, -0.93f), front(1.40f, 0.93f), front(2.13f, 0.90f), front(2.13f, -0.90f)}, {0, 0.5f, -1}, kPlastic);
    const auto closer = [&](float up, float x) { return front(up, x) + Vec3{0, 0.003f, -0.005f}; };
    shape.plate({closer(1.46f, -0.87f), closer(1.46f, 0.87f), closer(2.08f, 0.84f), closer(2.08f, -0.84f)}, {0, 0.5f, -1}, kGlass);

    for (float side : {-1.0f, 1.0f}) {
        const auto aside = [&](float along, float up, float away) {
            return Vec3{side * (0.985f - kNarrower * (up - kBelt) + away), up, along};
        };
        const Vec3 from{side, 0, 0};
        shape.plate({aside(-2.63f, 1.42f, 0.004f), aside(-1.56f, 1.42f, 0.004f), aside(-1.56f, 2.16f, 0.004f), aside(-2.20f, 2.16f, 0.004f)}, from, kPlastic);
        shape.plate({aside(-2.56f, 1.46f, 0.008f), aside(-1.60f, 1.46f, 0.008f), aside(-1.60f, 2.12f, 0.008f), aside(-2.18f, 2.12f, 0.008f)}, from, kGlass);
        // The edges of the door.
        const auto line = [&](float along, float up, float to_along, float to_up) {
            const float wide_along = up == to_up ? 0 : 0.010f, wide_up = up == to_up ? 0.010f : 0;
            const float x = side * 1.022f;
            shape.plate({{x, up, along}, {x, up + wide_up, along + wide_along}, {x, to_up + wide_up, to_along + wide_along}, {x, to_up, to_along}}, from, kPlastic);
        };
        line(-1.52f, 0.56f, -1.52f, 1.35f);
        line(-2.66f, 1.02f, -2.66f, 1.35f);
    }
    return made(shape);
}

// The tyre and its rim, looking to the right (+x), around the origin.
Triangles wheel() {
    Sculpture shape;
    constexpr float r = kWheel;
    shape.turn({{-0.125f, r * 0.60f}, {-0.135f, r * 0.72f}, {-0.135f, r * 0.86f}, {-0.120f, r * 0.95f}, {-0.095f, r * 0.99f}, {-0.030f, r},
                {-0.030f, r * 0.965f}, {-0.018f, r * 0.965f}, {-0.018f, r}, {0.018f, r}, {0.018f, r * 0.965f}, {0.030f, r * 0.965f}, {0.030f, r},
                {0.095f, r * 0.99f}, {0.120f, r * 0.95f}, {0.135f, r * 0.86f}, {0.135f, r * 0.72f}, {0.125f, r * 0.60f}}, {}, kRubber, 48);
    shape.turn({{0.118f, r * 0.62f}, {0.130f, r * 0.60f}, {0.120f, r * 0.56f}, {0.045f, r * 0.52f}, {0.030f, r * 0.46f}, {0.060f, r * 0.30f},
                {0.085f, r * 0.24f}, {0.085f, r * 0.13f}, {0.135f, r * 0.11f}, {0.145f, 0}}, {}, kAluminium, 48);
    shape.turn({{-0.10f, 0}, {-0.10f, r * 0.62f}}, {}, kSteel, 32);
    for (int i = 0; i < 10; ++i) {  // the holes of the rim, then its nuts
        const float turn = 6.2832f * static_cast<float>(i) / 10, c = std::cos(turn), s = std::sin(turn);
        std::vector<Vec3> hole;
        for (int k = 0; k < 10; ++k) {
            const float a = 6.2832f * static_cast<float>(k) / 10, up = r * 0.385f + 0.022f * std::cos(a), side = 0.022f * std::sin(a);
            const float x = 0.034f + (r * 0.46f - up) / (r * 0.16f) * 0.030f;
            hole.push_back({x, up * c - side * s, up * s + side * c});
        }
        shape.plate(hole, {1, 0, 0}, kPlastic);
        const float nut = r * 0.185f;
        shape.turn({{0.085f, 0.011f}, {0.100f, 0.010f}, {0.102f, 0}}, {0, nut * c, nut * s}, kChrome, 6);
    }
    return made(shape);
}

// Everything straight that does not move.
std::vector<Box> body() {
    constexpr float middle = (kBoxFront + kBoxBack) / 2, length = kBoxBack - kBoxFront;
    std::vector<Box> all = {
        // The box: its walls, painted outside and light inside.
        block({0, kFloor - 0.05f, middle}, {2 * kSide - 0.04f, 0.10f, length}, kSteel),
        block({0, kFloor + 0.004f, middle}, {2 * kSide - 0.10f, 0.012f, length - 0.06f}, kFloorWood),
        block({0, kRoof - 0.025f, middle}, {2 * kSide - 0.02f, 0.05f, length}, kBoxPaint, 0.02f),
        block({0, kRoof - 0.055f, middle}, {2 * kSide - 0.10f, 0.012f, length - 0.06f}, kInside),
        block({0, (kFloor + kRoof) / 2, kBoxFront + 0.025f}, {2 * kSide - 0.02f, kRoof - kFloor, 0.05f}, kBoxPaint, 0.02f),
        block({0, (kFloor + kRoof) / 2, kBoxFront + 0.056f}, {2 * kSide - 0.10f, kRoof - kFloor - 0.08f, 0.010f}, kInside),
        // The frame below, and between the cab and the box.
        block({-0.38f, 0.60f, 0.55f}, {0.09f, 0.18f, 4.6f}, kSteel),
        block({0.38f, 0.60f, 0.55f}, {0.09f, 0.18f, 4.6f}, kSteel),
        rod({0, kWheel, kBack}, {1.7f, 0.13f, 0.13f}, kSteel),
        rod({0, kWheel, kFront}, {1.6f, 0.10f, 0.10f}, kSteel),
        block({0, kWheel, kBack}, {0.30f, 0.30f, 0.34f}, kSteel, 0.10f),
        rod({-0.72f, 0.56f, 0.05f}, {0.42f, 0.42f, 0.95f}, kAluminium),                       // fuel
        block({0.74f, 0.56f, 0.05f}, {0.40f, 0.36f, 0.70f}, kPlastic, 0.03f),               // batteries
        // The front.
        block({0, 0.52f, -2.97f}, {2.08f, 0.26f, 0.16f}, kPlastic, 0.06f),
        block({0, 0.98f, -2.985f}, {1.22f, 0.36f, 0.03f}, kPlastic, 0.012f),
        block({0, 0.50f, -3.055f}, {0.52f, 0.11f, 0.012f}, kPlate, 0.004f),
        block({0, 2.40f, -1.62f}, {1.50f, 0.10f, 0.42f}, kPaint, 0.05f),
        // The back: bumper, step, plate, and the frame of the doors.
        block({0, 0.48f, 2.90f}, {2.02f, 0.13f, 0.12f}, kSteel, 0.03f),
        block({0, 0.66f, 2.94f}, {2.02f, 0.12f, 0.05f}, kPlastic, 0.015f),
        block({0, 0.66f, 2.972f}, {0.52f, 0.11f, 0.012f}, kPlate, 0.004f),
        block({0, kRoof - 0.05f, kBoxBack}, {2 * kSide, 0.10f, 0.06f}, kAluminium, 0.012f),
        block({0, kFloor - 0.03f, kBoxBack}, {2 * kSide, 0.10f, 0.06f}, kAluminium, 0.012f),
    };
    for (int i = 0; i < 4; ++i)  // the grille
        all.push_back(block({0, 0.86f + 0.08f * static_cast<float>(i), -3.004f}, {1.14f, 0.022f, 0.020f}, kChrome, 0.008f));
    for (float x : {-0.62f, -0.20f, 0.20f, 0.62f}) all.push_back(block({x, 2.462f, -1.66f}, {0.10f, 0.035f, 0.05f}, kOrange, 0.012f));

    for (float side : {-1.0f, 1.0f}) {
        const auto add = [&](Vec3 center, Vec3 size, const Paint& paint, float round = 0) {
            center.x *= side;
            all.push_back(block(center, size, paint, round));
        };
        constexpr float high = (kFloor + kRoof) / 2, tall = kRoof - kFloor;
        add({kSide - 0.020f, high, middle}, {0.04f, tall, length}, kBoxPaint);
        add({kSide - 0.046f, high, middle}, {0.010f, tall - 0.10f, length - 0.06f}, kInside);
        // Rails along the edges of the box, with rivets.
        add({kSide - 0.004f, kRoof - 0.045f, middle}, {0.035f, 0.09f, length}, kAluminium, 0.012f);
        add({kSide - 0.004f, kFloor - 0.03f, middle}, {0.035f, 0.12f, length}, kAluminium, 0.012f);
        for (float z : {kBoxFront + 0.035f, kBoxBack - 0.035f}) add({kSide - 0.004f, high, z}, {0.036f, tall, 0.07f}, kAluminium, 0.012f);
        add({kSide - 0.03f, high, kBoxBack}, {0.07f, tall, 0.06f}, kAluminium, 0.012f);
        for (int i = 0; i < 22; ++i)
            for (float y : {kRoof - 0.045f, kFloor - 0.03f})
                add({kSide + 0.014f, y, kBoxFront + 0.14f + 0.191f * static_cast<float>(i)}, {0.006f, 0.014f, 0.014f}, kSteel, 0.003f);
        for (float z : {-1.2f, 0.75f, 2.8f}) add({kSide + 0.016f, kFloor - 0.03f, z}, {0.012f, 0.035f, 0.09f}, kOrange, 0.004f);
        // Under the box: a guard between the wheels, mudguards and flaps.
        for (float y : {0.42f, 0.60f}) add({kSide - 0.03f, y, 0.10f}, {0.03f, 0.09f, 1.75f}, kAluminium, 0.010f);
        add({0.88f, 0.90f, kBack}, {0.32f, 0.03f, 0.80f}, kPlastic, 0.010f);
        add({0.88f, 0.52f, kBack + 0.50f}, {0.30f, 0.46f, 0.014f}, kPlastic);
        // Lights.
        add({0.80f, 0.98f, -2.985f}, {0.32f, 0.22f, 0.05f}, kPlastic, 0.025f);
        add({0.75f, 0.98f, -3.006f}, {0.17f, 0.15f, 0.03f}, kHeadlight, 0.014f);
        add({0.91f, 0.98f, -3.004f}, {0.07f, 0.15f, 0.03f}, kOrange, 0.014f);
        add({0.76f, 0.50f, -3.046f}, {0.18f, 0.08f, 0.02f}, kHeadlight, 0.009f);
        add({0.80f, 0.66f, 2.974f}, {0.34f, 0.10f, 0.02f}, kPlastic, 0.006f);
        add({0.87f, 0.66f, 2.984f}, {0.14f, 0.07f, 0.02f}, kRed, 0.006f);
        add({0.72f, 0.66f, 2.984f}, {0.10f, 0.07f, 0.02f}, kOrange, 0.006f);
        // The cab: handle, step, mirror and wiper.
        add({1.032f, 1.20f, -1.66f}, {0.03f, 0.035f, 0.17f}, kPlastic, 0.012f);
        add({0.98f, 0.50f, -1.475f}, {0.10f, 0.05f, 0.09f}, kSteel, 0.01f);
        add({1.07f, 1.55f, -2.60f}, {0.17f, 0.025f, 0.03f}, kPlastic, 0.010f);
        add({1.07f, 1.96f, -2.52f}, {0.22f, 0.025f, 0.03f}, kPlastic, 0.010f);
        add({1.145f, 1.75f, -2.56f}, {0.17f, 0.42f, 0.08f}, kPlastic, 0.035f);
        add({1.145f, 1.75f, -2.518f}, {0.13f, 0.36f, 0.006f}, kChrome);

        // On each side, the prompt of a terminal: ">_", read from the outside.
        const float x = side * (kSide + 0.004f), back = side > 0 ? 1.0f : -1.0f;
        constexpr float kDot = 0.16f;
        for (int i = 0; i < 5; ++i) {
            const float along = static_cast<float>(i < 3 ? i : 4 - i), up = 2.12f - static_cast<float>(i) * kDot;
            all.push_back(block({x, up, 0.75f + back * (0.45f - along * kDot)}, {0.006f, kDot, kDot}, kGreen));
        }
        all.push_back(block({x, 2.12f - 4 * kDot, 0.75f - back * 0.25f}, {0.006f, 0.10f, 0.52f}, kGreen));
    }
    return all;
}

// A door at the back, from its hinge at the origin towards -side.
std::vector<Box> door(float side) {
    constexpr float high = (kFloor + kRoof) / 2, tall = kRoof - kFloor - 0.13f;
    std::vector<Box> all = {
        block({-side * 0.50f, high, 0.02f}, {0.985f, tall, 0.045f}, kBoxPaint, 0.010f),
        block({-side * 0.50f, high, -0.008f}, {0.93f, tall - 0.06f, 0.008f}, kInside),
        block({-side * 0.24f, high, 0.044f}, {0.012f, tall - 0.10f, 0.006f}, kPlastic),
    };
    for (float x : {0.62f, 0.86f}) {  // the rods that lock it
        all.push_back(rod({-side * x, high, 0.062f}, {0.028f, tall - 0.04f, 0.028f}, kChrome));
        for (float y : {-0.80f, -0.25f, 0.35f, 0.80f}) all.push_back(block({-side * x, high + y, 0.055f}, {0.075f, 0.05f, 0.030f}, kSteel, 0.008f));
        all.push_back(block({-side * (x - 0.09f), 1.42f, 0.078f}, {0.22f, 0.035f, 0.018f}, kChrome, 0.007f));
    }
    for (float y : {-0.75f, 0.0f, 0.75f}) all.push_back(block({-side * 0.05f, high + y, 0.050f}, {0.14f, 0.06f, 0.024f}, kSteel, 0.008f));
    return all;
}

}  // namespace

TruckModel::TruckModel(const Truck& truck) {
    static const Triangles kCab = cab(), kWheelShape = wheel();
    static const std::vector<Box> kBody = body(), kDoors[] = {door(-1), door(1)};
    const Mat4 place = translation(truck.place()) * rotation_y(truck.yaw());
    parts_.push_back({place, kBody, nullptr});
    parts_.push_back({place, {}, kCab});
    for (float side : {-1.0f, 1.0f}) {
        const Mat4 hinge = place * translation({side * (kSide - 0.02f), 0, kBoxBack + 0.03f}) * rotation_y(-side * kDoorOpen * truck.doors());
        parts_.push_back({hinge, kDoors[side > 0], nullptr});
        for (float axle : {kFront, kBack}) {
            // The same wheel, turned around for the left side.
            const Mat4 facing = side > 0 ? translation({}) : rotation_y(3.14159265f);
            const float turned = truck.rolled() / kWheel;
            parts_.push_back({place * translation({side * 0.875f, kWheel, axle}) * facing * rotation_x(-side * turned), {}, kWheelShape});
        }
    }
}

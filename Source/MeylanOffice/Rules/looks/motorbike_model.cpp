#include "looks/motorbike_model.h"

#include <cmath>
#include <numbers>

#include "looks/sculpture.h"

namespace {

using Paint = Sculpture::Paint;
using Point = Sculpture::Point;
using Triangles = std::shared_ptr<const std::vector<ModelVertex>>;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr Paint kPaint{{0.34f, 0.015f, 0.012f}, {0.14f, 0.35f}};
constexpr Paint kChrome{{0.80f, 0.82f, 0.85f}, {0.14f, 0.95f}};
constexpr Paint kSteel{{0.28f, 0.29f, 0.31f}, {0.35f, 0.85f}};
constexpr Paint kBlack{{0.035f, 0.035f, 0.038f}, {0.35f, 0.3f}};
constexpr Paint kRubber{{0.04f, 0.04f, 0.042f}, {0.85f, 0}};
constexpr Paint kLeather{{0.045f, 0.032f, 0.026f}, {0.55f, 0}};
constexpr Paint kHeadlight{{1.00f, 0.93f, 0.78f}, {0.08f, 0, Relief::None, Glow::Led}};
constexpr Paint kTailLight{{1.00f, 0.03f, 0.02f}, {0.15f, 0, Relief::None, Glow::Led}};

constexpr float kFrontAxle = -1.12f, kBackAxle = 0.80f;
constexpr float kFrontWheel = 0.36f, kBackWheel = 0.33f;  // radius
constexpr float kShake = 0.0012f;                         // metres: the motor

Box block(Vec3 center, Vec3 size, const Paint& paint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, paint.color, false, paint.surface};
    return round > 0 ? box.rounded(round) : box;
}

Triangles made(const Sculpture& sculpture) { return std::make_shared<const std::vector<ModelVertex>>(sculpture.triangles()); }

// A tyre, its rim and its spokes, around the origin.
Triangles wheel(float radius, float half) {
    Sculpture shape;
    const float in = radius * 0.74f;
    shape.turn({{-half * 0.7f, in}, {-half, radius * 0.86f}, {-half * 0.85f, radius * 0.95f}, {-half * 0.4f, radius * 0.995f}, {0, radius},
                {half * 0.4f, radius * 0.995f}, {half * 0.85f, radius * 0.95f}, {half, radius * 0.86f}, {half * 0.7f, in}}, {}, kRubber, 56);
    shape.turn({{-half * 0.75f, in * 1.03f}, {-half * 0.75f, in * 0.96f}, {0, in * 0.90f}, {half * 0.75f, in * 0.96f}, {half * 0.75f, in * 1.03f}}, {}, kChrome, 56);
    shape.turn({{-0.07f, 0}, {-0.07f, 0.035f}, {-0.05f, 0.05f}, {0.05f, 0.05f}, {0.07f, 0.035f}, {0.07f, 0}}, {}, kChrome, 20);
    for (int i = 0; i < 28; ++i) {
        const float from = 2 * kPi * static_cast<float>(i) / 28, to = from + (i % 4 < 2 ? 0.30f : -0.30f), side = i % 2 ? 0.045f : -0.045f;
        shape.pipe({{side, 0.045f * std::cos(from), 0.045f * std::sin(from)}, {0, in * 0.92f * std::cos(to), in * 0.92f * std::sin(to)}}, 0.0035f, kChrome);
    }
    return made(shape);
}

// One of the two, along +x from its foot, with the blades that cool it.
Triangles cylinder() {
    Sculpture shape;
    std::vector<Point> profile{{0, 0}, {0, 0.060f}};
    for (int i = 0; i < 8; ++i) {
        const float at = 0.025f + 0.022f * static_cast<float>(i);
        for (const Point& p : {Point{at, 0.060f}, Point{at, 0.088f}, Point{at + 0.009f, 0.088f}, Point{at + 0.009f, 0.060f}}) profile.push_back(p);
    }
    profile.push_back({0.205f, 0.060f});
    shape.turn(profile, {}, kSteel, 32);
    shape.turn({{0.205f, 0.060f}, {0.205f, 0.080f}, {0.235f, 0.082f}, {0.262f, 0.064f}, {0.272f, 0.030f}, {0.274f, 0}}, {}, kChrome, 32);
    return made(shape);
}

Triangles body() {
    Sculpture shape;
    // The tank, like a drop.
    const Hull tank({{-0.50f, 0.920f, 0.030f, 0.035f}, {-0.46f, 0.915f, 0.085f, 0.075f}, {-0.36f, 0.905f, 0.135f, 0.110f}, {-0.22f, 0.890f, 0.150f, 0.120f},
                     {-0.05f, 0.860f, 0.128f, 0.095f}, {0.08f, 0.825f, 0.085f, 0.060f}, {0.14f, 0.805f, 0.040f, 0.030f}});
    shape.cover(tank, tank.begin(), tank.end(), 0, 2 * kPi, 0, kPaint);
    shape.turn({{-0.012f, 0.0f}, {-0.012f, 0.028f}, {0.012f, 0.028f}, {0.012f, 0}}, {0, 1.0f, -0.24f}, kChrome, 20);

    // The seat: low for the one who drives, higher behind.
    std::vector<Point> seat{{0.06f, 0.800f}, {0.16f, 0.765f}, {0.40f, 0.765f}, {0.50f, 0.860f}, {0.86f, 0.885f}, {0.94f, 0.865f}, {0.92f, 0.815f}, {0.55f, 0.755f}, {0.40f, 0.690f}, {0.10f, 0.700f}};
    for (std::size_t corner : {5u, 3u, 1u}) seat = Sculpture::rounded(seat, corner, 0.035f);
    shape.extrude(seat, 0.145f, 0, 0.030f, kLeather);

    // The mudguard of the back wheel.
    std::vector<Point> guard;
    constexpr int kArc = 18;
    for (int i = 0; i <= 2 * kArc + 1; ++i) {
        const bool outside = i <= kArc;
        const float share = static_cast<float>(outside ? i : 2 * kArc + 1 - i) / kArc, angle = (-0.05f + 0.93f * share) * kPi, r = kBackWheel + (outside ? 0.075f : 0.055f);
        guard.push_back({kBackAxle + r * std::cos(angle), kBackWheel + r * std::sin(angle)});
    }
    shape.extrude(guard, 0.125f, 0, 0.008f, kPaint);

    for (float side : {-1.0f, 1.0f}) {
        const auto pipe = [&](std::vector<Vec3> path, float radius, const Paint& paint) {
            for (Vec3& point : path) point.x *= side;
            shape.pipe(path, radius, paint);
        };
        pipe({{0.085f, kFrontWheel, kFrontAxle}, {0.085f, 0.72f, -0.80f}}, 0.030f, kChrome);  // the fork
        pipe({{0.085f, 0.70f, -0.817f}, {0.085f, 1.04f, -0.52f}}, 0.022f, kChrome);
        pipe({{0.05f, 1.05f, -0.50f}, {0.09f, 1.20f, -0.47f}, {0.16f, 1.29f, -0.45f}, {0.30f, 1.32f, -0.42f}, {0.38f, 1.30f, -0.36f}, {0.42f, 1.27f, -0.18f}}, 0.0135f, kChrome);  // the handlebar
        pipe({{0.393f, 1.290f, -0.305f}, {0.423f, 1.268f, -0.17f}}, 0.020f, kRubber);
        pipe({{0.30f, 1.32f, -0.42f}, {0.33f, 1.43f, -0.43f}}, 0.006f, kChrome);               // a mirror
        pipe({{0.03f, 0.96f, -0.47f}, {0.10f, 0.62f, -0.42f}, {0.13f, 0.26f, -0.30f}, {0.14f, 0.22f, 0.25f}, {0.15f, kBackWheel, kBackAxle}}, 0.020f, kBlack);  // the frame
        pipe({{0.03f, 0.86f, -0.42f}, {0.09f, 0.70f, 0.10f}, {0.13f, 0.66f, 0.45f}, {0.15f, kBackWheel, kBackAxle}}, 0.017f, kBlack);
        pipe({{0.14f, 0.24f, -0.34f}, {0.27f, 0.31f, -0.46f}}, 0.014f, kChrome);               // where the feet rest
        pipe({{0.14f, 0.30f, 0.40f}, {0.27f, 0.36f, 0.42f}}, 0.014f, kChrome);
    }
    shape.pipe({{-0.135f, 0.58f, 0.90f}, {-0.135f, 1.02f, 1.02f}, {-0.10f, 1.24f, 1.08f}, {0.10f, 1.24f, 1.08f}, {0.135f, 1.02f, 1.02f}, {0.135f, 0.58f, 0.90f}}, 0.012f, kChrome);
    // The exhaust pipes, on the right.
    shape.pipe({{0.07f, 0.66f, -0.27f}, {0.17f, 0.62f, -0.33f}, {0.21f, 0.48f, -0.34f}, {0.22f, 0.32f, -0.20f}, {0.22f, 0.27f, 0.05f}, {0.22f, 0.26f, 1.22f}}, 0.034f, kChrome);
    shape.pipe({{0.07f, 0.66f, 0.10f}, {0.17f, 0.60f, 0.10f}, {0.21f, 0.46f, 0.12f}, {0.225f, 0.37f, 0.26f}, {0.225f, 0.35f, 1.08f}}, 0.034f, kChrome);
    // The air filter, and the cover of the belt.
    shape.turn({{0.10f, 0}, {0.10f, 0.075f}, {0.17f, 0.080f}, {0.185f, 0.065f}, {0.190f, 0}}, {0, 0.66f, -0.085f}, kChrome, 28);
    shape.turn({{-0.190f, 0}, {-0.185f, 0.085f}, {-0.170f, 0.100f}, {-0.13f, 0.100f}}, {0, 0.38f, -0.05f}, kChrome, 28);
    return made(shape);
}

std::vector<Box> blocks() {
    std::vector<Box> all = {
        block({0, 0.375f, -0.07f}, {0.27f, 0.27f, 0.33f}, kSteel, 0.085f),
        block({0, 0.385f, 0.22f}, {0.24f, 0.21f, 0.30f}, kSteel, 0.060f),
        block({0, 1.035f, -0.52f}, {0.23f, 0.045f, 0.075f}, kChrome, 0.018f),
        block({0, 0.86f, -0.67f}, {0.20f, 0.040f, 0.060f}, kChrome, 0.015f),
        block({0, 0.975f, -0.665f}, {0.185f, 0.185f, 0.190f}, kChrome, 0.088f),  // the headlight
        block({0, 0.975f, -0.752f}, {0.140f, 0.140f, 0.030f}, kHeadlight, 0.014f),
        block({0, 0.74f, 1.165f}, {0.11f, 0.055f, 0.035f}, kTailLight, 0.016f),
        block({0, 0.60f, 1.215f}, {0.20f, 0.12f, 0.008f}, kSteel, 0.003f),
        block({0, 1.10f, 1.045f}, {0.20f, 0.22f, 0.045f}, kLeather, 0.020f),     // for the back of Lolo
    };
    for (float side : {-1.0f, 1.0f}) all.push_back(block({side * 0.33f, 1.465f, -0.43f}, {0.105f, 0.075f, 0.022f}, kChrome, 0.010f));
    return all;
}

}  // namespace

Mat4 MotorbikeModel::place(const Ride& ride) {
    const float time = ride.time();
    return translation(ride.place() + Vec3{0, kShake * std::sin(time * 71), 0}) * rotation_y(ride.yaw()) * rotation_z(kShake * 3 * std::sin(time * 53));
}

const MotorbikeModel::Seat& MotorbikeModel::front() {
    static const Seat seat{{0, 0.865f, 0.30f}, {0.41f, 1.295f, -0.215f}, {0.215f, 0.375f, -0.42f}, -0.06f};
    return seat;
}

const MotorbikeModel::Seat& MotorbikeModel::back() {
    static const Seat seat{{0, 0.965f, 0.62f}, {0.185f, 1.08f, 0.34f}, {0.215f, 0.425f, 0.44f}, 0.16f};
    return seat;
}

Vec3 MotorbikeModel::headlight() { return {0, 0.975f, -0.80f}; }

MotorbikeModel::MotorbikeModel(const Ride& ride) {
    static const Triangles kBody = body(), kCylinder = cylinder(), kFront = wheel(kFrontWheel, 0.050f), kBack = wheel(kBackWheel, 0.095f);
    static const std::vector<Box> kBlocks = blocks();
    const Mat4 at = place(ride);
    parts_.push_back({at, kBlocks, nullptr});
    parts_.push_back({at, {}, kBody});
    for (float side : {-1.0f, 1.0f})  // leaning forwards, and backwards
        parts_.push_back({at * translation({0, 0.47f, -0.085f + side * 0.045f}) * rotation_x(side * 0.39f) * rotation_z(kPi / 2), {}, kCylinder});
    parts_.push_back({at * translation({0, kFrontWheel, kFrontAxle}) * rotation_x(-ride.rolled() / kFrontWheel), {}, kFront});
    parts_.push_back({at * translation({0, kBackWheel, kBackAxle}) * rotation_x(-ride.rolled() / kBackWheel), {}, kBack});
}

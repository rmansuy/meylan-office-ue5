#include "looks/helicopter_model.h"

#include <cmath>
#include <numbers>
#include <utility>

#include "looks/hull.h"
#include "looks/sculpture.h"

namespace {

using Paint = Sculpture::Paint;
using Triangles = std::shared_ptr<const std::vector<ModelVertex>>;

constexpr Paint kNavy{{0.075f, 0.15f, 0.30f}, {0.22f, 0.25f}};
constexpr Paint kOrange{{1.00f, 0.42f, 0.07f}, {0.28f, 0.1f}};
constexpr Paint kWhite{{0.92f, 0.92f, 0.90f}, {0.28f, 0.05f}};
constexpr Paint kGlass{{0.05f, 0.075f, 0.09f}, {0.06f, 0.35f}};
constexpr Paint kDark{{0.06f, 0.062f, 0.068f}, {0.6f, 0}};
constexpr Paint kInside{{0.16f, 0.165f, 0.175f}, {0.85f, 0, Relief::Fabric}};
constexpr Paint kSteel{{0.50f, 0.52f, 0.55f}, {0.35f, 0.85f}};
constexpr Paint kBlade{{0.085f, 0.088f, 0.095f}, {0.5f, 0.1f}};
constexpr Paint kRed{{0.85f, 0.05f, 0.03f}, {0.15f, 0}};
constexpr Paint kGreen{{0.05f, 0.75f, 0.20f}, {0.15f, 0}};
constexpr Paint kLamp{{0.95f, 0.95f, 0.90f}, {0.08f, 0, Relief::None, Glow::Led}};

constexpr float kDegree = std::numbers::pi_v<float> / 180;
constexpr float kMast = 1.52f;                 // height of the rotor
constexpr float kTailX = 0.20f, kTailY = 1.02f, kTailZ = 5.32f;  // the small rotor

Box block(Vec3 center, Vec3 size, const Paint& paint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, paint.color, false, paint.surface};
    return round > 0 ? box.rounded(round) : box;
}

Box rod(Vec3 center, Vec3 size, const Paint& paint) {
    Box box = block(center, size, paint);
    box.shape = Shape::Cylinder;
    return box;
}

const Hull& cabin() {
    static const Hull hull({{-2.02f, -0.36f, 0.02f, 0.02f}, {-1.94f, -0.34f, 0.28f, 0.19f}, {-1.70f, -0.27f, 0.54f, 0.42f},
                            {-1.30f, -0.12f, 0.74f, 0.66f}, {-0.80f, -0.01f, 0.84f, 0.80f}, {0.00f, 0.02f, 0.87f, 0.83f},
                            {0.80f, 0.03f, 0.86f, 0.80f}, {1.35f, 0.10f, 0.74f, 0.67f}, {1.90f, 0.22f, 0.47f, 0.45f},
                            {2.45f, 0.31f, 0.26f, 0.28f}, {3.30f, 0.36f, 0.20f, 0.22f}, {5.20f, 0.46f, 0.12f, 0.14f}, {5.42f, 0.47f, 0.02f, 0.02f}});
    return hull;
}

// The engine, on the roof.
const Hull& engine() {
    static const Hull hull({{-0.62f, 0.80f, 0.10f, 0.04f}, {-0.45f, 0.86f, 0.30f, 0.16f}, {0.00f, 0.92f, 0.42f, 0.28f},
                            {0.90f, 0.92f, 0.42f, 0.28f}, {1.60f, 0.84f, 0.32f, 0.24f}, {2.30f, 0.66f, 0.14f, 0.12f}, {2.50f, 0.60f, 0.03f, 0.03f}});
    return hull;
}

Triangles body() {
    Sculpture shape;
    const Hull &hull = cabin(), &top = engine();
    const auto patch = [&](const Hull& on, float from, float to, float low, float high, float above, const Paint& paint) {
        shape.cover(on, from, to, low * kDegree, high * kDegree, above, paint);
    };
    patch(hull, hull.begin(), hull.end(), 0, 360, 0, kNavy);
    patch(top, top.begin(), top.end(), 0, 360, 0, kNavy);

    // The large windows at the front, cut by thin pillars, and the ones at the feet of the pilot.
    for (const auto& [low, high] : {std::pair{26.0f, 87.0f}, {93.0f, 154.0f}}) {
        patch(hull, -1.72f, -0.72f, low, high, 0.004f, kDark);
        patch(hull, -1.69f, -0.75f, low + 2, high - 2, 0.008f, kGlass);
    }
    for (const auto& [low, high] : {std::pair{-62.0f, -18.0f}, {198.0f, 242.0f}}) patch(hull, -1.74f, -1.20f, low, high, 0.006f, kGlass);
    // On each side: the door of the pilot, then the one of the passengers, open on the right.
    patch(hull, -0.66f, -0.12f, 6, 52, 0.006f, kGlass);
    patch(hull, -0.66f, -0.12f, 128, 174, 0.006f, kGlass);
    patch(hull, 0.02f, 0.92f, 128, 174, 0.006f, kGlass);
    patch(hull, -0.06f, 1.02f, -46, 56, 0.005f, kOrange);
    patch(hull, -0.02f, 0.98f, -43, 53, 0.009f, kInside);
    // Its colors.
    patch(hull, -1.60f, -0.10f, -14, -4, 0.004f, kOrange);
    patch(hull, -1.60f, 1.70f, 184, 194, 0.004f, kOrange);
    patch(hull, 1.06f, 1.70f, -14, -4, 0.004f, kOrange);
    patch(hull, 3.95f, 4.25f, 0, 360, 0.004f, kOrange);
    patch(hull, 4.33f, 4.41f, 0, 360, 0.004f, kWhite);
    // The air goes in there, behind a grid.
    for (const auto& [low, high] : {std::pair{8.0f, 62.0f}, {118.0f, 172.0f}}) patch(top, 0.10f, 0.72f, low, high, 0.005f, kDark);

    // The fin, above and below the tail, and the two small wings.
    const std::vector<Sculpture::Point> fin{{4.72f, 0.50f}, {5.28f, 1.52f}, {5.62f, 1.55f}, {5.46f, 0.52f}, {5.56f, -0.18f}, {5.30f, -0.18f}, {4.98f, 0.36f}};
    shape.extrude(fin, 0.045f, 0, 0.022f, kOrange);

    // The skids: bent up at the front, on two arched tubes.
    for (float side : {-1.0f, 1.0f}) {
        const float x = side * 1.22f;
        shape.pipe({{x, -0.92f, -1.98f}, {x, -1.14f, -1.80f}, {x, -1.245f, -1.55f}, {x, -1.27f, -1.25f}, {x, -1.27f, 0.2f}, {x, -1.27f, 1.65f}}, 0.045f, kSteel);
        // The step where the player stands.
        shape.pipe({{side * 1.02f, -1.02f, -0.62f}, {side * 1.10f, -1.02f, -0.62f}}, 0.022f, kSteel);
    }
    for (float z : {-0.95f, 0.85f}) {
        std::vector<Vec3> arc;
        for (int i = -8; i <= 8; ++i) {
            const float t = static_cast<float>(i) / 8;
            arc.push_back({1.22f * t, -0.76f - 0.50f * std::pow(std::abs(t), 2.6f), z});
        }
        shape.pipe(arc, 0.036f, kSteel);
    }
    shape.pipe({{0.22f, 0.98f, 1.35f}, {0.30f, 1.12f, 1.62f}, {0.34f, 1.18f, 1.95f}}, 0.105f, kSteel);  // exhaust
    shape.pipe({{0.335f, 1.174f, 1.90f}, {0.342f, 1.182f, 1.957f}}, 0.085f, kDark);
    shape.pipe({{0, 0.62f, 1.9f}, {0, 0.62f, 3.4f}, {0, 0.63f, 5.0f}}, 0.035f, kNavy);  // the shaft of the small rotor
    shape.pipe({{0, 0.95f, 0.10f}, {0, kMast + 0.03f, 0.10f}}, 0.055f, kSteel);
    shape.pipe({{0, 0.46f, kTailZ}, {kTailX, kTailY, kTailZ}}, 0.030f, kSteel);
    return std::make_shared<const std::vector<ModelVertex>>(shape.triangles());
}

std::vector<Box> details() {
    std::vector<Box> all = {
        block({0, 0.46f, 4.45f}, {1.70f, 0.045f, 0.38f}, kNavy, 0.02f),
        block({0, -0.77f, 0.10f}, {0.62f, 0.05f, 0.9f}, kDark, 0.02f),
        block({0, -0.80f, -0.75f}, {0.16f, 0.10f, 0.16f}, kLamp, 0.04f),
        block({0, 1.60f, 5.45f}, {0.05f, 0.09f, 0.09f}, kRed, 0.02f),
        rod({0, -0.83f, 1.05f}, {0.05f, 0.18f, 0.05f}, kDark),  // antenna
        rod({0, 0.92f, 2.90f}, {0.018f, 0.72f, 0.018f}, kDark),
        // Seen through the open door: a bench and its back.
        block({0.62f, -0.36f, 0.48f}, {0.36f, 0.12f, 0.80f}, kDark, 0.04f),
        block({0.70f, 0.22f, 0.98f}, {0.10f, 0.06f, 0.10f}, kSteel, 0.02f),
        block({0.89f, 0.20f, -0.02f}, {0.035f, 0.55f, 0.035f}, kOrange, 0.015f),  // to hold on
    };
    for (float side : {-1.0f, 1.0f}) {
        all.push_back(block({side * 0.86f, 0.50f, 4.47f}, {0.035f, 0.42f, 0.46f}, kOrange, 0.015f));
        all.push_back(block({side * 0.90f, 0.46f, 4.30f}, {0.05f, 0.05f, 0.08f}, side > 0 ? kGreen : kRed, 0.02f));
        all.push_back(block({side * 1.22f, -1.315f, 0.1f}, {0.075f, 0.02f, 2.2f}, kDark, 0.008f));  // under the skids
    }
    for (int i = 0; i < 5; ++i)  // the grids of the engine
        for (float side : {-1.0f, 1.0f}) all.push_back(block({side * 0.408f, 1.0f, 0.16f + 0.125f * static_cast<float>(i)}, {0.04f, 0.20f, 0.014f}, kSteel, 0.004f));
    return all;
}

// One blade, from the middle towards -z, a little twisted, thin at its back edge.
Triangles blade(float length, float wide, float root) {
    Sculpture shape;
    constexpr int kPieces = 10;
    const auto corner = [&](int piece, float across, float thick) {
        const float t = static_cast<float>(piece) / kPieces, far = root + (length - root) * t;
        const float twist = 0.16f * (1 - t), x = across * wide * (t > 0.95f ? 0.7f : 1.0f);
        return Vec3{x, thick - x * twist - 0.012f * length * t * t, -far};
    };
    // Its section: front edge, top, back edge, bottom.
    constexpr float kAcross[] = {-0.40f, -0.12f, 0.60f, -0.12f}, kThick[] = {0, 0.018f, 0, -0.014f};
    for (int i = 0; i < kPieces; ++i)
        for (int k = 0; k < 4; ++k) {
            const int next = (k + 1) % 4;
            const Vec3 a = corner(i, kAcross[k], kThick[k]), b = corner(i + 1, kAcross[k], kThick[k]);
            const Vec3 c = corner(i + 1, kAcross[next], kThick[next]), d = corner(i, kAcross[next], kThick[next]);
            const Vec3 away{0, k < 2 ? 1.0f : -1.0f, 0};
            const Paint& paint = i == kPieces - 1 ? kOrange : kBlade;
            shape.plate({a, b, c}, away, paint);
            shape.plate({a, c, d}, away, paint);
        }
    shape.plate({corner(kPieces, -0.40f, 0), corner(kPieces, -0.12f, 0.018f), corner(kPieces, 0.60f, 0), corner(kPieces, -0.12f, -0.014f)}, {0, 0, -1}, kOrange);
    return std::make_shared<const std::vector<ModelVertex>>(shape.triangles());
}

}  // namespace

HelicopterModel::HelicopterModel(const Arrival& arrival) {
    static const Triangles kBody = body(), kLong = blade(5.0f, 0.32f, 0.42f), kShort = blade(0.86f, 0.17f, 0.10f);
    static const std::vector<Box> kDetails = details();
    // Leaning forwards to speed up.
    const Mat4 place = translation(arrival.helicopter()) * rotation_y(arrival.yaw()) * rotation_x(-0.06f);
    parts_.push_back({place, kDetails, nullptr});
    parts_.push_back({place, {}, kBody});

    constexpr float kTurn = 2 * std::numbers::pi_v<float>;
    const Mat4 mast = place * translation({0, kMast, 0.10f}) * rotation_y(arrival.rotor());
    for (int i = 0; i < 3; ++i) {
        std::vector<Box> arm = {block({0, 0, -0.30f}, {0.11f, 0.05f, 0.46f}, kSteel, 0.02f)};
        if (i == 0) arm.push_back(rod({0, 0.01f, 0}, {0.26f, 0.09f, 0.26f}, kSteel));
        parts_.push_back({mast * rotation_y(kTurn * static_cast<float>(i) / 3), arm, kLong});
    }
    // The small rotor turns in the plane of the fin: its blades are made flat, then put upright.
    const Mat4 tail = place * translation({kTailX, kTailY, kTailZ}) * rotation_x(arrival.rotor() * 1.7f) * rotation_z(kTurn / 4);
    for (int i = 0; i < 2; ++i) {
        std::vector<Box> hub;
        if (i == 0) hub.push_back(rod({0, 0, 0}, {0.12f, 0.07f, 0.12f}, kSteel));
        parts_.push_back({tail * rotation_y(kTurn * static_cast<float>(i) / 2), hub, kShort});
    }
}

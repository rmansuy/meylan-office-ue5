#include "looks/sky_life.h"

#include <cmath>

#include "looks/sculpture.h"

namespace {

using Paint = Sculpture::Paint;
using Triangles = std::shared_ptr<const std::vector<ModelVertex>>;

constexpr Paint kFeathers{{0.055f, 0.055f, 0.065f}, {0.8f, 0}};
constexpr float kBedTime = 0.55f;  // of the night: nobody flies any more

Triangles made(const Sculpture& shape) { return std::make_shared<const std::vector<ModelVertex>>(shape.triangles()); }

// Half a bird and its wing, to the right (+x); it flies to the north (-z).
Triangles wing(float side) {
    Sculpture shape;
    for (float from : {1.0f, -1.0f}) {
        shape.plate({{0, 0, -0.10f}, {side * 0.26f, 0.02f, -0.14f}, {side * 0.24f, 0.02f, 0.03f}, {0, 0, 0.10f}}, {0, from, 0}, kFeathers);
        shape.plate({{side * 0.26f, 0.02f, -0.14f}, {side * 0.58f, 0, 0.02f}, {side * 0.24f, 0.02f, 0.03f}}, {0, from, 0}, kFeathers);
        shape.plate({{0, 0.01f, -0.24f}, {side * 0.05f, 0.01f, -0.12f}, {side * 0.05f, 0, 0.12f}, {side * 0.07f, 0, 0.28f}, {0, 0, 0.26f}}, {0, from, 0}, kFeathers);
    }
    return made(shape);
}

// The canopy in an arc, its lines, and someone who sits below.
Triangles glider(Vec3 color) {
    Sculpture shape;
    const Paint cloth{color, {0.7f, 0}}, other{color * 0.35f + Vec3{0.6f, 0.6f, 0.6f}, {0.7f, 0}}, line{{0.2f, 0.2f, 0.2f}, {0.8f, 0}}, body{{0.05f, 0.06f, 0.09f}, {0.8f, 0}};
    constexpr int kCells = 14;
    const auto at = [](int i, float along) {
        const float turn = (static_cast<float>(i) / kCells - 0.5f) * 2.0f, chord = 1 - 0.55f * turn * turn * turn * turn;
        return Vec3{5.4f * std::sin(turn), 7.2f + 2.6f * (std::cos(turn) - 1) + (along < 0 ? 0.12f : 0), along * chord};
    };
    for (int i = 0; i < kCells; ++i)
        for (float from : {1.0f, -1.0f}) shape.plate({at(i, -1.2f), at(i + 1, -1.2f), at(i + 1, 1.2f), at(i, 1.2f)}, {0, from, 0}, i % 7 < 2 ? other : cloth);
    for (int i : {1, 4, 10, 13}) shape.pipe({at(i, -0.4f), {i < 7 ? -0.25f : 0.25f, 0.55f, 0}}, 0.012f, line);
    shape.pipe({{0, 0.75f, 0.05f}, {0, 0.05f, 0.10f}, {0, 0, -0.35f}, {0, -0.10f, -0.85f}}, 0.19f, body);
    shape.pipe({{0, 0.82f, 0.02f}, {0, 0.98f, 0.02f}}, 0.12f, other);
    return made(shape);
}

}  // namespace

SkyLife::SkyLife(float seconds, float night) {
    if (night > kBedTime) return;
    static const Triangles kWings[] = {wing(-1), wing(1)};
    static const Triangles kColors[] = {glider({0.80f, 0.16f, 0.05f}), glider({0.05f, 0.30f, 0.75f}), glider({0.85f, 0.62f, 0.05f})};
    const float leaving = 120 * night * night;  // they go up and away

    for (int i = 0; i < kBirds; ++i) {
        // A flock that turns around the building, each one a little apart.
        const float own = static_cast<float>(i), turn = seconds * 0.16f - 0.055f * own - 0.03f * std::sin(own * 2.4f + seconds * 0.5f);
        const float away = 46 + 7 * std::sin(turn * 2) + 2.2f * std::sin(own * 1.9f) + leaving;
        const Vec3 place{away * std::cos(turn), 21 + 3 * std::sin(turn * 3 + own) + leaving * 0.5f, -14 - away * 0.8f * std::sin(turn)};
        // Some wing beats, then it glides.
        const float beat = std::sin(seconds * 9 + own * 1.7f) * (std::sin(seconds * 0.6f + own) > -0.2f ? 0.55f : 0.08f) + 0.12f;
        const Mat4 body = translation(place) * rotation_y(-turn) * rotation_z(0.25f);
        for (int side = 0; side < 2; ++side) parts_.push_back({body * rotation_z(side ? beat : -beat), {}, kWings[side]});
    }
    for (int i = 0; i < kGliders; ++i) {
        const float own = static_cast<float>(i), turn = seconds * (0.030f + 0.006f * own) + own * 2.2f;
        const Vec3 middle{-60 + 75 * own, 62 + 14 * own + 5 * std::sin(seconds * 0.05f + own) + leaving, -150 + 25 * own};
        const float wide = 34 + 8 * own;
        parts_.push_back({translation(middle + Vec3{wide * std::cos(turn), 0, -wide * std::sin(turn)}) * rotation_y(-turn) * rotation_z(0.28f), {}, kColors[i]});
    }
}

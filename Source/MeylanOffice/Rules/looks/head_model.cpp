#include "looks/head_model.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kWide = 256, kHigh = 362;         // of the picture, in its points
constexpr float kPoint = 0.38f / kHigh;           // metres for each of them
constexpr float kTop = 1.855f, kMiddle = -0.005f;  // y of the top of the picture, z of the axis of the head

// The outline of the head in the picture, and how deep it is there, from the top to the chin.
struct Slice {
    float down;          // points from the top
    float left, right;   // points
    float front, back;   // metres from the axis
};
constexpr std::array<Slice, 16> kSlices{{
    {7, 128, 134, 0.002f, 0.002f},   {10, 100, 160, 0.040f, 0.045f},  {20, 62, 203, 0.078f, 0.085f},   {40, 40, 221, 0.108f, 0.118f},
    {70, 20, 237, 0.125f, 0.142f},   {100, 11, 245, 0.131f, 0.152f},  {130, 13, 244, 0.131f, 0.152f},  {160, 29, 237, 0.130f, 0.146f},
    {200, 38, 231, 0.129f, 0.130f},  {230, 45, 224, 0.129f, 0.112f},  {260, 58, 212, 0.128f, 0.090f},  {290, 74, 198, 0.123f, 0.070f},
    {320, 93, 183, 0.110f, 0.055f},  {338, 110, 166, 0.088f, 0.045f}, {349, 125, 150, 0.055f, 0.030f}, {354, 136, 140, 0.020f, 0.010f},
}};

// What comes out of the face, or goes in: where it is in the picture, its size there, and how much.
struct Bump {
    float across, down, wide, high, out;
};
constexpr std::array<Bump, 12> kBumps{{
    {146, 180, 11, 26, 0.016f},   // the bridge of the nose
    {149, 207, 15, 13, 0.026f},   // its end
    {130, 213, 10, 8, 0.006f},    {168, 213, 10, 8, 0.006f},   // its sides
    {92, 166, 22, 12, -0.008f},   {183, 163, 22, 12, -0.008f},  // the eyes
    {96, 138, 32, 9, 0.005f},     {182, 134, 32, 9, 0.005f},    // the eyebrows
    {78, 208, 24, 24, 0.004f},    {208, 205, 20, 24, 0.004f},   // the cheeks
    {146, 246, 36, 10, 0.008f},   // the moustache
    {144, 312, 36, 26, 0.010f},   // the beard
}};

Slice at(float down) {
    for (std::size_t i = 1; i < kSlices.size(); ++i) {
        const Slice &a = kSlices[i - 1], &b = kSlices[i];
        if (down > b.down && i + 1 < kSlices.size()) continue;
        const float part = std::clamp((down - a.down) / (b.down - a.down), 0.0f, 1.0f);
        const auto mix = [part](float from, float to) { return from + (to - from) * part; };
        return {down, mix(a.left, b.left), mix(a.right, b.right), mix(a.front, b.front), mix(a.back, b.back)};
    }
    return kSlices.back();
}

float points(float down) { return kSlices.front().down + (kSlices.back().down - kSlices.front().down) * down; }

float smooth(float from, float to, float value) {
    const float part = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// Where the color of this place is in the picture. Behind, there is none: the hair of the edge goes on,
// and under it the neck.
std::array<float, 2> picture(float down, float around) {
    const float high = points(down);
    const Slice slice = at(high);
    const float middle = (slice.left + slice.right) / 2, half = (slice.right - slice.left) / 2;
    const float aside = std::min(std::abs(around), kPi / 2), side = around > 0 ? 1.0f : -1.0f;
    const float inside = half > 12 ? 1 - 7 / half : 0.4f;  // not on the very edge, which is blurred
    float across = middle + side * half * std::sin(aside) * inside;
    const float behind = smooth(kPi * 0.50f, kPi * 0.62f, std::abs(around));
    const float hair = 40 + 75 * std::min(1.0f, high / 235) + 2 * std::sin(around * 7);
    const Slice there = at(hair);
    const float edge = (there.left + there.right) / 2 + side * ((there.right - there.left) / 2 - 14);
    const float neck = smooth(250, 275, high);
    float row = high + (hair - high) * behind;
    across += (edge - across) * behind;
    across += ((side > 0 ? 246 : 10) - across) * behind * neck;
    row += (300 - row) * behind * neck;
    return {across / kWide, row / kHigh};
}

}  // namespace

Vec3 HeadModel::skin(float down, float around) {
    const float high = points(down);
    const Slice slice = at(high);
    const float middle = (slice.left + slice.right) / 2, half = (slice.right - slice.left) / 2;
    const float s = std::sin(around), c = std::cos(around);
    const float across = middle + half * s;
    // Flatter in front than a circle, as a face is.
    const float flat = c > 0 ? std::pow(c, 0.80f) : -std::pow(-c, 0.92f);
    float ahead = flat * (flat > 0 ? slice.front : slice.back);
    if (c > 0)
        for (const Bump& bump : kBumps) {
            const float x = (across - bump.across) / bump.wide, y = (high - bump.down) / bump.high;
            ahead += bump.out * std::exp(-x * x - y * y) * std::min(1.0f, c * 3);
        }
    // Locks of hair, on the top and behind.
    const float hair = std::max(1 - smooth(70, 100, high), smooth(0.1f, -0.25f, c) * (1 - smooth(225, 255, high)));
    const float lock = 1 + hair * (0.014f * std::sin(around * 19 + high * 0.05f) + 0.010f * std::sin(around * 31 - high * 0.08f));
    return {(kWide / 2 - (middle + half * s * lock)) * kPoint, kTop - high * kPoint, kMiddle - ahead * lock};
}

const std::vector<HeadModel::Corner>& HeadModel::triangles() {
    static const std::vector<Corner> made = [] {
        constexpr int kRows = 84, kSides = 96;
        const auto corner = [](int row, int side) {
            const float down = static_cast<float>(row) / kRows, around = -kPi + 2 * kPi * static_cast<float>(side) / kSides;
            constexpr float kStep = 0.004f;
            const float above = std::max(0.0f, down - kStep), below = std::min(1.0f, down + kStep);
            Vec3 normal = cross(skin(below, around) - skin(above, around), skin(down, around + kStep * 4) - skin(down, around - kStep * 4));
            if (row == 0) normal = {0, 1, 0};
            if (row == kRows) normal = {0, -1, 0};
            normal = normalize(normal);
            const Vec3 at = skin(down, around);
            if (row > 0 && row < kRows && dot(normal, at - Vec3{0, at.y, kMiddle}) < 0) normal = normal * -1.0f;
            const auto color = picture(down, around);
            return Corner{at, normal, color[0], color[1]};
        };
        std::vector<Corner> all;
        const auto add = [&](const Corner& a, const Corner& b, const Corner& c) {
            const bool turned = dot(cross(b.position - a.position, c.position - a.position), a.normal + b.normal + c.normal) < 0;
            all.insert(all.end(), {a, turned ? c : b, turned ? b : c});
        };
        for (int row = 0; row < kRows; ++row)
            for (int side = 0; side < kSides; ++side) {
                const Corner a = corner(row, side), b = corner(row, side + 1), c = corner(row + 1, side + 1), d = corner(row + 1, side);
                add(a, b, c);
                add(a, c, d);
            }
        // The ears, in the color of the skin next to the beard.
        constexpr int kEar = 12;
        for (float side : {-1.0f, 1.0f}) {
            const Slice slice = at(190);
            const Vec3 middle{side > 0 ? (kWide / 2 - slice.left) * kPoint - 0.002f : (kWide / 2 - slice.right) * kPoint + 0.002f, kTop - 190 * kPoint, 0.012f};
            const auto ear = [&](int i, int j) {
                const float up = kPi * static_cast<float>(i) / kEar, turn = 2 * kPi * static_cast<float>(j) / kEar;
                const Vec3 out{std::sin(up) * std::cos(turn), std::cos(up), std::sin(up) * std::sin(turn)};
                const Vec3 size{0.014f, 0.036f, 0.022f};
                const float hollow = 1 - 0.35f * smooth(0.6f, 1.0f, out.x * side);
                return Corner{middle + Vec3{out.x * size.x * hollow, out.y * size.y, out.z * size.z}, normalize(Vec3{out.x / size.x, out.y / size.y, out.z / size.z}), side > 0 ? 8 / kWide : 248 / kWide, 235 / kHigh};
            };
            for (int i = 0; i < kEar; ++i)
                for (int j = 0; j < kEar; ++j) {
                    add(ear(i, j), ear(i, j + 1), ear(i + 1, j + 1));
                    add(ear(i, j), ear(i + 1, j + 1), ear(i + 1, j));
                }
        }
        return all;
    }();
    return made;
}

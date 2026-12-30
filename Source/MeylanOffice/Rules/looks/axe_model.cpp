#include "looks/axe_model.h"

#include <array>
#include <cmath>

#include "looks/sculpture.h"

namespace {

using Paint = Sculpture::Paint;
using Triangles = std::shared_ptr<const std::vector<ModelVertex>>;

constexpr Paint kWood{{0.55f, 0.36f, 0.18f}, {0.5f, 0, Relief::Wood}};
constexpr Paint kRubber{{0.06f, 0.06f, 0.07f}, {0.85f, 0}};
constexpr Paint kSteel{{0.78f, 0.80f, 0.82f}, {0.22f, 0.95f}};
constexpr Paint kRed{{0.62f, 0.03f, 0.02f}, {0.35f, 0.1f}};
constexpr Paint kBlue{{0.02f, 0.16f, 0.60f}, {0.35f, 0.1f}};

constexpr float kBottom = -0.17f, kTop = 0.47f, kHead = 0.425f;  // heights
constexpr float kLeaning = 0.2f;  // radians

// The head from the back to the edge, seen from above: how far ahead, half its height and half its width.
struct Slice {
    float ahead, high, wide;
};
constexpr std::array<Slice, 7> kSlices{{{-0.050f, 0.026f, 0.015f}, {-0.022f, 0.028f, 0.019f}, {0.022f, 0.028f, 0.019f}, {0.050f, 0.030f, 0.012f},
                                        {0.095f, 0.046f, 0.007f}, {0.118f, 0.058f, 0.0045f}, {0.142f, 0.070f, 0.0f}}};
constexpr std::size_t kSharp = 5;  // the last slice before the bare steel
constexpr int kRows = 10;

Vec3 skin(std::size_t slice, int row, float side) {
    const Slice& s = kSlices[slice];
    const float up = 2.0f * static_cast<float>(row) / kRows - 1;
    const float round = s.ahead > 0.05f ? 0.022f * up * up * (s.ahead / 0.142f) : 0;  // the edge is an arc
    const float lower = s.ahead > 0.05f ? 0.10f * (s.ahead - 0.05f) : 0;
    return {side * s.wide, kHead + up * s.high - lower, -(s.ahead - round)};
}

void add_head(Sculpture& shape, const Paint& paint) {
    for (std::size_t i = 0; i + 1 < kSlices.size(); ++i) {
        const Paint& here = i >= kSharp ? kSteel : paint;
        for (float side : {-1.0f, 1.0f})
            for (int row = 0; row < kRows; ++row) {
                const Vec3 a = skin(i, row, side), b = skin(i + 1, row, side), c = skin(i + 1, row + 1, side), d = skin(i, row + 1, side);
                const Vec3 from = a + Vec3{side, 0, 0};
                shape.plate({a, b, c}, from, here);
                shape.plate({a, c, d}, from, here);
            }
        for (int row : {0, kRows}) {
            const Vec3 a = skin(i, row, -1), b = skin(i, row, 1), c = skin(i + 1, row, 1), d = skin(i + 1, row, -1);
            const Vec3 from = a + Vec3{0, row == 0 ? -1.0f : 1.0f, 0};
            shape.plate({a, b, c}, from, here);
            if (i + 2 < kSlices.size()) shape.plate({a, c, d}, from, here);
        }
    }
    const Vec3 back = skin(0, 0, -1);
    shape.plate({back, skin(0, 0, 1), skin(0, kRows, 1), skin(0, kRows, -1)}, back + Vec3{0, 0, 1}, paint);
}

Triangles made(const Paint& paint) {
    Sculpture shape;
    std::vector<Vec3> handle;
    for (int i = 0; i <= 12; ++i) {
        const float part = static_cast<float>(i) / 12;
        handle.push_back({0, kBottom + (kTop - kBottom) * part, 0.012f * std::sin(part * 5.5f)});  // a little curved
    }
    shape.pipe(handle, 0.0145f, kWood);
    shape.pipe({handle[0] + Vec3{0, -0.006f, 0}, handle[1], handle[2], handle[3], handle[4]}, 0.0165f, kRubber);
    add_head(shape, paint);
    return std::make_shared<const std::vector<ModelVertex>>(shape.triangles());
}

}  // namespace

AxeModel::AxeModel(Owner owner, const Mat4& placement) {
    static const Triangles red = made(kRed), blue = made(kBlue);
    parts_.push_back({placement, {}, owner == Owner::Lolo ? blue : red});
}

AxeModel AxeModel::leaning(Owner owner, const AxePlace& place) {
    constexpr float kAside = 1.5707963f;  // the blade along the wall
    return AxeModel(owner, translation(place.base) * rotation_y(place.yaw) * rotation_x(kLeaning) * translation({0, 0.02f - kBottom, 0}) * rotation_y(kAside));
}

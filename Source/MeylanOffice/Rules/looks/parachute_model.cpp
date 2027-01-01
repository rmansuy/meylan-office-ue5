#include "looks/parachute_model.h"

#include <cmath>

namespace {

constexpr Vec3 kDarkGrey{0.16f, 0.17f, 0.19f};
constexpr Vec3 kWhite{0.95f, 0.95f, 0.90f};
constexpr Vec3 kOrange{1.00f, 0.45f, 0.08f};
constexpr Surface kPaint{0.35f, 0.1f};
constexpr Surface kFabric{0.9f, 0};

Box block(Vec3 center, Vec3 size, Vec3 color, Surface surface = kPaint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, color, false, surface};
    return round > 0 ? box.rounded(round) : box;
}

}  // namespace

ParachuteModel::ParachuteModel(const Arrival& arrival, Vec3 feet) {
    const float open = arrival.canopy();
    if (open <= 0) return;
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
        parts_.push_back({place * tilt, {block({0, 0, 0}, {kRadius * kSpread * 1.03f, 0.22f, 2.4f},
                                                     i % 2 ? kWhite : kOrange, kFabric, 0.09f)}});
        if (i % 2) continue;
        // The lines, from the shoulders.
        const Mat4 pull{{c, -s, 0, 0, s, c, 0, 0, 0, 0, 1, 0, 0, 1.4f, 0, 1}};
        for (float z : {-0.9f, 0.6f}) {
            const float lean = z / kRadius;
            parts_.push_back({place * pull * rotation_x(lean), {block({0, kRadius * 0.62f, 0}, {0.012f, kRadius * 0.72f, 0.012f}, kDarkGrey, kFabric)}});
        }
    }
}

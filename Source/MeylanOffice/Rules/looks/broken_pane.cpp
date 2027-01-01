#include "looks/broken_pane.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "game/dice.h"

BrokenPane::BrokenPane(const Box& pane) {
    const Vec3 size = pane.max - pane.min, middle = (pane.min + pane.max) * 0.5f;
    const bool along_x = size.x > size.z;
    const Vec3 right = along_x ? Vec3{1, 0, 0} : Vec3{0, 0, 1}, up{0, 1, 0}, out = cross(right, up);
    const float half = std::max(size.x, size.z) / 2, high = size.y / 2;
    Dice dice(static_cast<std::uint32_t>(std::lround(std::abs(middle.x * 131 + middle.z * 37 + middle.y * 7))) + 1);

    // One side of the frame: from a corner, along it, with teeth towards the middle.
    const auto teeth = [&](Vec3 corner, Vec3 along, Vec3 inwards, float length, float longest) {
        for (float at = 0; at < length - 0.01f;) {
            const float wide = std::min(dice.between(0.06f, 0.24f), length - at);
            const float tall = dice.chance(0.15f) ? longest * 1.6f : dice.between(0.15f, 1) * longest;
            const Vec3 a = corner + along * at, b = a + along * wide;
            const Vec3 tip = a + along * (wide * dice.between(0.1f, 0.9f)) + inwards * tall;
            const bool good = dot(cross(b - a, tip - a), out) > 0;
            for (float side : {1.0f, -1.0f}) {
                const bool order = good == (side > 0);
                for (Vec3 place : {a, order ? b : tip, order ? tip : b}) triangles_.push_back({place, out * side, pane.color, pane.surface});
            }
            at += wide;
        }
    };
    const Vec3 low_left = middle - right * half - up * high, top_right = middle + right * half + up * high;
    teeth(low_left, right, up, 2 * half, std::min(0.32f, high));
    teeth(low_left, up, right, 2 * high, std::min(0.22f, half));
    teeth(top_right, right * -1.0f, up * -1.0f, 2 * half, std::min(0.20f, high));
    teeth(top_right, up * -1.0f, right * -1.0f, 2 * high, std::min(0.22f, half));
}

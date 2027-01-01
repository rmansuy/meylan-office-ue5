#include "looks/hull.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kSquare = 2.5f;  // 2 for an ellipse, more for a rounded rectangle

float curved(float x) { return std::copysign(std::pow(std::abs(x), 2 / kSquare), x); }

// From b to c, going smoothly on towards d and coming from a.
float between(float a, float b, float c, float d, float t) {
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

}  // namespace

Hull::Section Hull::at(float along) const {
    along = std::clamp(along, begin(), end());
    std::size_t i = 0;
    while (i + 2 < sections_.size() && sections_[i + 1].along < along) ++i;
    const Section &b = sections_[i], &c = sections_[i + 1];
    const Section &a = sections_[i > 0 ? i - 1 : 0], &d = sections_[std::min(i + 2, sections_.size() - 1)];
    const float t = (along - b.along) / (c.along - b.along);
    const auto size = [&](float Section::*part) {  // never beyond its neighbours: no bulge
        return std::clamp(between(a.*part, b.*part, c.*part, d.*part, t), std::min(b.*part, c.*part), std::max(b.*part, c.*part));
    };
    return {along, size(&Section::up), size(&Section::wide), size(&Section::high)};
}

Vec3 Hull::skin(float along, float angle) const {
    const Section s = at(along);
    return {s.wide * curved(std::cos(angle)), s.up + s.high * curved(std::sin(angle)), s.along};
}

Vec3 Hull::out(float along, float angle) const {
    constexpr float kStep = 0.02f;
    const Vec3 round = skin(along, angle + kStep) - skin(along, angle - kStep);
    const Vec3 ahead = skin(along + kStep, angle) - skin(along - kStep, angle);
    const Vec3 normal = cross(round, ahead);
    if (dot(normal, normal) < 1e-14f) return {0, 0, along < (begin() + end()) / 2 ? -1.0f : 1.0f};
    return normalize(normal);
}

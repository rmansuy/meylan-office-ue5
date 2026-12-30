#include "Stage/ShapeGeometry.h"

#include <array>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace {

constexpr int kAround = 16;       // sides of a cylinder
constexpr int kQuarter = 2;       // parts of a round edge
constexpr float kInside = 0.32f;  // radius of the hole of a tube
constexpr float kPi = std::numbers::pi_v<float>;

using Corner = ShapeGeometry::Corner;
using Data = std::vector<Corner>;

// One triangle, turned to be seen from the side of its normals.
void add(Data& data, std::array<Corner, 3> corners) {
    const auto at = [&](std::size_t i) { return corners[i].position + corners[i].shift * 0.2f; };
    const Vec3 across = cross(at(1) - at(0), at(2) - at(0));
    if (dot(across, across) < 1e-12f) return;  // no surface: at the pole of a sphere
    if (dot(across, corners[0].normal + corners[1].normal + corners[2].normal) < 0) std::swap(corners[1], corners[2]);
    data.insert(data.end(), corners.begin(), corners.end());
}

void add_quad(Data& data, const Corner& a, const Corner& b, const Corner& c, const Corner& d) {
    add(data, {a, b, c});
    add(data, {a, c, d});
}

Vec3 along(int axis, float length) {
    Vec3 v;
    v[axis] = length;
    return v;
}

void add_box(Data& data, bool bevelled) {
    const float moved = bevelled ? 1 : 0;
    // Towards the middle of the box, along the axes of "inwards".
    const auto corner = [](Vec3 position, Vec3 normal, Vec3 inwards) {
        for (int axis = 0; axis < 3; ++axis) inwards[axis] *= position[axis] > 0 ? -1.0f : 1.0f;
        return Corner{position, normal, inwards};
    };
    for (int k = 0; k < 3; ++k) {
        const int a = (k + 1) % 3, b = (k + 2) % 3;
        for (float s : {-0.5f, 0.5f}) {
            // A face, then the two edges it shares with the next axis: 6 faces and 12 edges in all.
            const Vec3 in_face = along(a, moved) + along(b, moved), out = along(k, s * 2);
            const auto on_face = [&](float x, float y) { return corner(along(k, s) + along(a, x) + along(b, y), out, in_face); };
            add_quad(data, on_face(-0.5f, -0.5f), on_face(0.5f, -0.5f), on_face(0.5f, 0.5f), on_face(-0.5f, 0.5f));
            if (!bevelled) continue;
            const Vec3 in_next = along(k, 1) + along(b, 1);
            for (float t : {-0.5f, 0.5f}) {
                const Vec3 low = along(k, s) + along(a, t) + along(b, -0.5f), high = low + along(b, 1);
                const Vec3 cut = normalize(along(k, s) + along(a, t));
                add_quad(data, corner(low, cut, in_face), corner(high, cut, in_face), corner(high, cut, in_next),
                         corner(low, cut, in_next));
            }
        }
    }
    if (!bevelled) return;
    for (float x : {-0.5f, 0.5f})
        for (float y : {-0.5f, 0.5f})
            for (float z : {-0.5f, 0.5f}) {
                const Vec3 p{x, y, z}, cut = normalize(p);
                add(data, {corner(p, cut, {0, 1, 1}), corner(p, cut, {1, 0, 1}), corner(p, cut, {1, 1, 0})});
            }
}

// The 8 parts of a sphere, moved to the corners of the box: flat faces and round edges between them.
void add_round_box(Data& data) {
    struct Step {
        float side, slope;  // which half of the box, and where the normal looks
    };
    std::vector<Step> steps;
    for (float side : {-1.0f, 1.0f})
        for (int i = 0; i <= kQuarter; ++i) {
            const float part = static_cast<float>(side < 0 ? kQuarter - i : i) / kQuarter;
            steps.push_back({side, side * std::tan(kPi / 4 * part)});
        }
    for (int k = 0; k < 3; ++k) {
        const int a = (k + 1) % 3, b = (k + 2) % 3;
        for (float s : {-1.0f, 1.0f}) {
            const auto corner = [&](const Step& x, const Step& y) {
                const Vec3 sides = along(k, s) + along(a, x.side) + along(b, y.side);
                const Vec3 normal = normalize(along(k, s) + along(a, x.slope) + along(b, y.slope));
                return Corner{sides * 0.5f, normal, normal - sides};
            };
            for (std::size_t i = 0; i + 1 < steps.size(); ++i)
                for (std::size_t j = 0; j + 1 < steps.size(); ++j)
                    add_quad(data, corner(steps[i], steps[j]), corner(steps[i + 1], steps[j]),
                             corner(steps[i + 1], steps[j + 1]), corner(steps[i], steps[j + 1]));
        }
    }
}

Vec3 around(float angle, float radius, float y) { return {radius * std::cos(angle), y, radius * std::sin(angle)}; }

float angle_of(int side) { return 2 * kPi * static_cast<float>(side) / kAround; }

// A wall around y, from the radius and height "low" to "high". The normal leans by "up".
void add_wall(Data& data, float low_radius, float low, float high_radius, float high, float outwards, float up) {
    for (int i = 0; i < kAround; ++i) {
        const float a = angle_of(i), b = angle_of(i + 1);
        const auto corner = [&](float angle, float radius, float y, float normal_angle) {
            Vec3 normal = around(normal_angle, outwards, up);
            return Corner{around(angle, radius, y), normalize(normal), {}};
        };
        // Where the radius is 0, each triangle keeps its own normal: the tip of a cone.
        const float mid = (a + b) / 2;
        add_quad(data, corner(a, low_radius, low, low_radius > 0 ? a : mid), corner(b, low_radius, low, low_radius > 0 ? b : mid),
                 corner(b, high_radius, high, high_radius > 0 ? b : mid), corner(a, high_radius, high, high_radius > 0 ? a : mid));
    }
}

// A flat ring at this height, seen from above (up = 1) or from below (-1).
void add_ring(Data& data, float inside, float outside, float y, float up) { add_wall(data, inside, y, outside, y, 0, up); }

void add_sphere(Data& data) {
    constexpr int rings = 10;
    const auto corner = [](int ring, int side) {
        const float height = kPi * static_cast<float>(ring) / rings;
        const Vec3 normal = around(angle_of(side), std::sin(height), -std::cos(height));
        return Corner{normal * 0.5f, normal, {}};
    };
    for (int ring = 0; ring < rings; ++ring)
        for (int side = 0; side < kAround; ++side)
            add_quad(data, corner(ring, side), corner(ring, side + 1), corner(ring + 1, side + 1), corner(ring + 1, side));
}

Data make(Shape shape, bool bevelled) {
    Data data;
    switch (shape) {
        case Shape::Round:
            add_round_box(data);
            break;
        case Shape::Cylinder:
            add_wall(data, 0.5f, -0.5f, 0.5f, 0.5f, 1, 0);
            add_ring(data, 0, 0.5f, 0.5f, 1);
            add_ring(data, 0, 0.5f, -0.5f, -1);
            break;
        case Shape::Tube:
            add_wall(data, 0.5f, -0.5f, 0.5f, 0.5f, 1, 0);
            add_wall(data, kInside, -0.5f, kInside, 0.5f, -1, 0);
            add_ring(data, kInside, 0.5f, 0.5f, 1);
            add_ring(data, kInside, 0.5f, -0.5f, -1);
            break;
        case Shape::Sphere:
            add_sphere(data);
            break;
        case Shape::Cone:
            add_wall(data, 0.5f, -0.5f, 0, 0.5f, 1, 0.5f);
            add_ring(data, 0, 0.5f, -0.5f, -1);
            break;
        default:
            add_box(data, bevelled);
    }
    return data;
}

}  // namespace

const std::vector<ShapeGeometry::Corner>& ShapeGeometry::corners(Shape shape, bool bevelled) {
    static std::array<std::vector<Corner>, static_cast<std::size_t>(Shape::Count) + 1> made;
    auto& data = made[shape == Shape::Box && bevelled ? made.size() - 1 : static_cast<std::size_t>(shape)];
    if (data.empty()) data = make(shape, bevelled);
    return data;
}

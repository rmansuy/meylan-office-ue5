#include "game/landscape.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace {

constexpr int kSectors = 168;
constexpr float kRingGrowth = 1.06f;  // each ring of triangles is this much wider than the one before

float random(int x, int y, int seed) {
    auto h = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(y) * 668265263u +
             static_cast<std::uint32_t>(seed) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xffffffu) / 16777216.0f;
}

// Smooth bumps from 0 to 1, one for each unit.
float noise(float x, float y, int seed) {
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
    float u = x - fx, v = y - fy;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    const float low = std::lerp(random(ix, iy, seed), random(ix + 1, iy, seed), u);
    const float high = std::lerp(random(ix, iy + 1, seed), random(ix + 1, iy + 1, seed), u);
    return std::lerp(low, high, v);
}

// Bumps of several sizes. sharp: summits with an edge instead of round tops.
float rough(float x, float y, int seed, bool sharp) {
    float sum = 0, part = 0.5f;
    for (int i = 0; i < 5; ++i, x = x * 2.07f + 13, y = y * 2.07f + 7, part *= 0.5f) {
        const float n = noise(x, y, seed + i);
        sum += part * (sharp ? 1 - std::abs(2 * n - 1) : n);
    }
    return sum / 0.96875f;
}

float smooth(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

Vec3 mix(Vec3 a, Vec3 b, float t) { return a * (1 - t) + b * t; }

}  // namespace

float Landscape::height(float x, float z) const {
    x -= middle_.x;
    z -= middle_.z;
    const float r = std::hypot(x, z), f = flat_;
    // The flat ground ends under a first slope, so that no two surfaces are at the same height.
    const float hills = smooth(f, f + 50, r) * 4 + smooth(f, f + 300, r) * 18 * rough(x / 110, z / 110, 1, false);
    const float forests = smooth(f + 150, f + 900, r) * 190 * rough(x / 420, z / 420, 11, false);
    // 1 across the valley, 0 along it: north is -z, east is +x.
    const float across = r > 0 ? std::abs(x + z) / (r * std::numbers::sqrt2_v<float>) : 0;
    const float summits = smooth(f + 600, f + 2200, r) * (0.25f + 0.75f * across) * 1500 *
                          std::pow(rough(x / 1100, z / 1100, 23, true), 1.7f);
    return hills + forests + summits - 1;
}

Vec3 Landscape::color(float height, Vec3 normal, float shade) const {
    constexpr Vec3 grass{0.38f, 0.55f, 0.24f}, forest{0.15f, 0.29f, 0.17f}, rock{0.50f, 0.50f, 0.52f}, snow{0.95f, 0.96f, 1.0f};
    Vec3 c = mix(grass, forest, smooth(20, 70, height + 30 * (shade - 0.5f)));
    const float steep = smooth(0.80f, 0.60f, normal.y) * smooth(50, 140, height);
    c = mix(c, rock, std::max(steep, smooth(380, 500, height)));
    c = mix(c, snow, smooth(540, 660, height + 140 * (shade - 0.5f)) * smooth(0.45f, 0.70f, normal.y));
    return c * (0.93f + 0.14f * shade);
}

std::vector<ModelVertex> Landscape::triangles() const {
    std::vector<float> rings{flat_};
    while (rings.back() < kFar) rings.push_back(rings.back() * kRingGrowth);
    // A point for each ring and sector, not quite on the grid: the land must not look like a web.
    const auto point = [&](std::size_t ring, int sector) {
        const int s = ((sector % kSectors) + kSectors) % kSectors, id = static_cast<int>(ring);
        const float moved = ring == 0 ? 0 : 0.6f * (random(s, id, 101) - 0.5f);
        const float angle = 2 * std::numbers::pi_v<float> * (static_cast<float>(s) + 0.5f * static_cast<float>(ring % 2) + moved) / kSectors;
        const float r = rings[ring] * (ring == 0 ? 1 : 1 + (kRingGrowth - 1) * 0.6f * (random(s, id, 202) - 0.5f));
        const float x = middle_.x + r * std::cos(angle), z = middle_.z + r * std::sin(angle);
        return Vec3{x, middle_.y + height(x, z), z};
    };
    std::vector<ModelVertex> vertices;
    const auto add = [&](Vec3 a, Vec3 b, Vec3 c, int id) {
        Vec3 normal = cross(b - a, c - a);
        if (normal.y < 0) {
            std::swap(b, c);
            normal = normal * -1.0f;
        }
        normal = normalize(normal);
        const float above = (a.y + b.y + c.y) / 3 - middle_.y;
        const Vec3 paint = color(above, normal, random(id, id / 7, 303));
        for (Vec3 p : {a, b, c}) vertices.push_back({p, normal, paint, Surface{0.95f}});
    };
    for (std::size_t ring = 0; ring + 1 < rings.size(); ++ring)
        for (int s = 0; s < kSectors; ++s) {
            // The next ring is half a sector further around.
            const int shift = ring % 2 == 0 ? 0 : 1, id = static_cast<int>(ring) * kSectors * 2 + s * 2;
            add(point(ring, s), point(ring, s + 1), point(ring + 1, s + shift), id);
            add(point(ring, s + 1 - shift), point(ring + 1, s + 1), point(ring + 1, s), id + 1);
        }
    return vertices;
}

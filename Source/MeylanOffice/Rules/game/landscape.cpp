#include "game/landscape.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>

namespace {

constexpr int kSectors = 640;
constexpr float kRingGrowth = 1.0142f;  // each ring of triangles is this much wider than the one before
constexpr float kFinest = 0.013f;       // no bump smaller than this part of the distance: the triangles are too large for it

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

// Bumps of several sizes, from 0 to 1.
float rough(float x, float y, int seed) {
    float sum = 0, part = 0.5f;
    for (int i = 0; i < 5; ++i, x = x * 2.07f + 13, y = y * 2.07f + 7, part *= 0.5f) sum += part * noise(x, y, seed + i);
    return sum / 0.96875f;
}

float smooth(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// Ridges and the ravines between them, from 0 to about 1, for each `size` metres. The small ridges
// only grow on the large ones, as water digs them: the bottom of the valleys stays smooth.
float ridges(float x, float z, float size, float finest, int seed) {
    // Pushed sideways first: no ridge is straight.
    const float push_x = noise(x / size * 1.3f, z / size * 1.3f, seed + 50) - 0.5f, push_z = noise(x / size * 1.3f, z / size * 1.3f, seed + 60) - 0.5f;
    x = x / size + 0.55f * push_x;
    z = z / size + 0.55f * push_z;
    float sum = 0, part = 0.52f, above = 1;
    for (int i = 0; i < 9; ++i, size *= 0.49f, part *= 0.55f) {
        const float seen = smooth(finest, finest * 2, size);
        if (seen <= 0) break;
        float n = 1 - std::abs(2 * noise(x, z, seed + i) - 1);
        n *= n * above;
        above = std::clamp(n * 1.9f, 0.0f, 1.0f);
        sum += n * part * seen;
        // Turned each time, so that the grid of the noise is never seen.
        const float turned = (x * 0.80f - z * 0.60f) * 2.04f + 13.7f;
        z = (x * 0.60f + z * 0.80f) * 2.04f + 7.3f;
        x = turned;
    }
    return sum;
}

}  // namespace

float Landscape::height(float x, float z) const {
    x -= middle_.x;
    z -= middle_.z;
    const float r = std::hypot(x, z), f = flat_;
    const float finest = r * kFinest;
    // The flat ground ends under a first slope, so that no two surfaces are at the same height.
    const float hills = smooth(f, f + 50, r) * 4 + smooth(f, f + 300, r) * 18 * rough(x / 110, z / 110, 1);
    const float forests = smooth(f + 150, f + 900, r) * (150 * rough(x / 420, z / 420, 11) + 90 * ridges(x, z, 380, finest, 71));
    // 1 across the valley, 0 along it: north is -z, east is +x.
    const float across = r > 0 ? std::abs(x + z) / (r * std::numbers::sqrt2_v<float>) : 0;
    const float range = 0.55f + 0.75f * rough(x / 1500, z / 1500, 37);  // some summits are higher than others
    const float summits = smooth(f + 500, f + 2100, r) * (0.22f + 0.78f * across) * range * 1290 * ridges(x, z, 1250, finest, 23);
    return hills + forests + summits - 1;
}

// A forest at the foot of the mountains, and copses in the valley.
float Landscape::woods(float x, float z) const {
    const float high = height(x, z), r = std::hypot(x - middle_.x, z - middle_.z);
    const float uneven = rough(x / 70, z / 70, 91) - 0.5f;
    const float forest = smooth(14, 40, high + 50 * uneven);
    const float copses = smooth(0.565f, 0.61f, rough(x / 120, z / 120, 83)) * smooth(flat_ + 25, flat_ + 70, r);
    return std::max(forest, copses);
}

std::vector<Landscape::Tree> Landscape::trees() const {
    constexpr float kBetween = 8.5f;
    std::vector<Tree> found;
    const int count = static_cast<int>(kTrees / kBetween);
    for (int i = -count; i <= count; ++i)
        for (int j = -count; j <= count; ++j) {
            const float x = middle_.x + kBetween * (static_cast<float>(i) + 0.8f * (random(i, j, 401) - 0.5f));
            const float z = middle_.z + kBetween * (static_cast<float>(j) + 0.8f * (random(i, j, 402) - 0.5f));
            const float r = std::hypot(x - middle_.x, z - middle_.z);
            if (r < flat_ + 15 || r > kTrees) continue;
            // Fewer and fewer at the end, and some alone in the meadows.
            const float chance = std::max(woods(x, z), 0.012f) * (1 - smooth(kTrees * 0.75f, kTrees, r));
            if (random(i, j, 403) < chance) found.push_back({{x, middle_.y + height(x, z), z}, 7 + 8 * random(i, j, 404)});
        }
    return found;
}

Landscape::Mesh Landscape::mesh() const {
    std::vector<float> rings{flat_};
    while (rings.back() < kFar) rings.push_back(rings.back() * kRingGrowth);
    const int count = static_cast<int>(rings.size());
    const auto number = [](int ring, int sector) { return ring * kSectors + (sector + kSectors) % kSectors; };

    // A point for each ring and sector, not quite on the grid: the land must not look like a web.
    Mesh mesh;
    for (int ring = 0; ring < count; ++ring)
        for (int s = 0; s < kSectors; ++s) {
            const float moved = ring == 0 ? 0 : 0.5f * (random(s, ring, 101) - 0.5f);
            const float angle = 2 * std::numbers::pi_v<float> * (static_cast<float>(s) + 0.5f * static_cast<float>(ring % 2) + moved) / kSectors;
            const float r = rings[static_cast<std::size_t>(ring)] * (ring == 0 ? 1 : 1 + (kRingGrowth - 1) * 0.5f * (random(s, ring, 202) - 0.5f));
            const float x = middle_.x + r * std::cos(angle), z = middle_.z + r * std::sin(angle);
            mesh.places.push_back({x, middle_.y + height(x, z), z});
            mesh.woods.push_back(woods(x, z));
        }

    const auto place = [&](int i) { return mesh.places[static_cast<std::size_t>(i)]; };
    mesh.normals.assign(mesh.places.size(), {});
    const auto add = [&](int a, int b, int c) {
        Vec3 normal = cross(place(b) - place(a), place(c) - place(a));  // longer for a larger triangle
        if (normal.y < 0) {
            std::swap(b, c);
            normal = normal * -1.0f;
        }
        for (int corner : {a, b, c}) {
            mesh.triangles.push_back(corner);
            Vec3& sum = mesh.normals[static_cast<std::size_t>(corner)];
            sum = sum + normal;
        }
    };
    for (int ring = 0; ring + 1 < count; ++ring)
        for (int s = 0; s < kSectors; ++s) {
            const int shift = ring % 2;  // the next ring is half a sector further around
            add(number(ring, s), number(ring, s + 1), number(ring + 1, s + shift));
            add(number(ring, s + 1 - shift), number(ring + 1, s + 1), number(ring + 1, s));
        }
    for (Vec3& normal : mesh.normals) normal = normalize(normal);

    // Compared with the land around, near and further.
    for (int ring = 0; ring < count; ++ring)
        for (int s = 0; s < kSectors; ++s) {
            const float r = rings[static_cast<std::size_t>(ring)];
            float higher = 0;
            for (const int away : {3, 8}) {
                float around = 0;
                for (const auto& [up, side] : {std::pair{away, 0}, {-away, 0}, {0, away}, {0, -away}})
                    around += place(number(std::clamp(ring + up, 0, count - 1), s + side)).y / 4;
                higher += (place(number(ring, s)).y - around) / (r * 0.0125f * static_cast<float>(away));
            }
            mesh.open.push_back(std::clamp(0.5f + 0.9f * higher, 0.0f, 1.0f));
        }
    return mesh;
}

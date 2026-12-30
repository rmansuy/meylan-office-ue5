#include "game/light_finder.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

namespace {

constexpr float kStep = 1.0f / 16;       // when a room grows
constexpr float kHalfWall = 0.07f;       // a room goes to the middle of its walls, to light the doorways
constexpr float kPillar = 1.0f;          // smaller than that, an obstacle does not end a room
constexpr float kFade = 0.8f;
constexpr float kFarthest = 6;           // from a panel to the end of its box, in a long corridor
constexpr float kDeepest = 6.5f;         // from a panel to the floor, over the stairs
constexpr float kSample = 0.25f;         // between two points of the floor looked at from the sun
constexpr float kPatch = 2.0f;           // side of the patches of sunshine
const std::vector<const Box*> kNothing;

}  // namespace

LightFinder::LightFinder(const Level& level, Vec3 to_sun) : level_(level) {
    if (level.boxes.empty()) return;
    Vec3 end = level.boxes[0].max;
    origin_ = level.boxes[0].min;
    for (const Box& box : level.boxes)
        for (int axis = 0; axis < 3; ++axis) {
            origin_[axis] = std::min(origin_[axis], box.min[axis]);
            end[axis] = std::max(end[axis], box.max[axis]);
        }
    across_ = static_cast<int>(end.x - origin_.x) + 1;
    along_ = static_cast<int>(end.z - origin_.z) + 1;
    columns_.resize(static_cast<std::size_t>(across_) * static_cast<std::size_t>(along_));
    for (const Box& box : level.boxes) {
        if (box.glass || box.surface.glow == Glow::Lamp) continue;
        for (int z = static_cast<int>(box.min.z - origin_.z); z <= static_cast<int>(box.max.z - origin_.z); ++z)
            for (int x = static_cast<int>(box.min.x - origin_.x); x <= static_cast<int>(box.max.x - origin_.x); ++x)
                columns_[static_cast<std::size_t>(z * across_ + x)].push_back(&box);
    }
    find_panels();
    find_bounces(to_sun);
}

const std::vector<const Box*>& LightFinder::column(float x, float z) const {
    const int i = static_cast<int>(std::floor(x - origin_.x)), j = static_cast<int>(std::floor(z - origin_.z));
    if (i < 0 || j < 0 || i >= across_ || j >= along_) return kNothing;
    return columns_[static_cast<std::size_t>(j * across_ + i)];
}

void LightFinder::find_panels() {
    for (const Box& box : level_.boxes) {
        if (box.surface.glow != Glow::Lamp) continue;
        RoomLight light;
        light.center = {(box.min.x + box.max.x) / 2, box.min.y, (box.min.z + box.max.z) / 2};
        light.half_x = (box.max.x - box.min.x) / 2;
        light.half_z = (box.max.z - box.min.z) / 2;
        light.power = light.half_x * light.half_z * 4;
        find_room(light);
        lights_.push_back(light);
    }
}

float LightFinder::closed(const std::vector<const Box*>& near_ceiling, float x0, float z0, float x1, float z1) const {
    float walls = 0, pillars = 0;
    for (const Box* box : near_ceiling) {
        const float x = std::min(x1, box->max.x) - std::max(x0, box->min.x);
        const float z = std::min(z1, box->max.z) - std::max(z0, box->min.z);
        if (x <= 0.001f || z <= 0.001f) continue;
        const bool pillar = box->max.x - box->min.x <= kPillar && box->max.z - box->min.z <= kPillar;
        // Along the strip only: a wall may start in the middle of its width.
        (pillar ? pillars : walls) += x1 - x0 < z1 - z0 ? z / (z1 - z0) : x / (x1 - x0);
    }
    // Short pieces of wall, one after the other, still make a wall.
    return walls > 0 || pillars > 0.5f ? std::min(walls + pillars, 1.0f) : 0;
}

void LightFinder::find_room(RoomLight& light) const {
    const float top = light.center.y;
    std::vector<const Box*> near_ceiling;
    for (const Box& box : level_.boxes)
        if (!box.glass && box.surface.glow != Glow::Lamp && box.min.y < top - 0.05f && box.max.y > top - 0.10f)
            near_ceiling.push_back(&box);

    float x0 = light.center.x - light.half_x, x1 = light.center.x + light.half_x;
    float z0 = light.center.z - light.half_z, z1 = light.center.z + light.half_z;
    const float west = origin_.x, east = origin_.x + static_cast<float>(across_);
    const float north = origin_.z, south = origin_.z + static_cast<float>(along_);
    bool stopped[4] = {};
    while (!(stopped[0] && stopped[1] && stopped[2] && stopped[3])) {
        const float strips[4][4] = {{x0 - kStep, z0, x0, z1}, {x0, z0 - kStep, x1, z0}, {x1, z0, x1 + kStep, z1}, {x0, z1, x1, z1 + kStep}};
        for (int side = 0; side < 4; ++side) {
            if (stopped[side]) continue;
            const auto& s = strips[side];
            const float wall = closed(near_ceiling, s[0], s[1], s[2], s[3]);
            const bool far = std::abs(s[side] - (side % 2 == 0 ? light.center.x : light.center.z)) > kFarthest;
            if (wall > 0 || far || s[0] < west || s[1] < north || s[2] > east || s[3] > south) {
                stopped[side] = true;
                light.fades[side] = far || (wall > 0 && wall < 0.25f) ? kFade : 0;
                continue;
            }
            if (side == 0) x0 = s[0];
            if (side == 1) z0 = s[1];
            if (side == 2) x1 = s[2];
            if (side == 3) z1 = s[3];
            break;  // the strips of the other sides are now too short
        }
    }

    float ground = top;
    for (float x = x0 + 0.1f; x < x1; x += 0.5f)
        for (float z = z0 + 0.1f; z < z1; z += 0.5f) ground = std::min(ground, floor_under(x, top - 0.02f, z));
    light.min = {x0 - kHalfWall, ground - 0.05f, z0 - kHalfWall};
    light.max = {x1 + kHalfWall, top + 0.1f, z1 + kHalfWall};
}

float LightFinder::floor_under(float x, float y, float z) const {
    float ground = y - kDeepest;
    for (const Box* box : column(x, z))
        if (box->min.y < y && box->max.y <= y && box->min.x <= x && x <= box->max.x && box->min.z <= z && z <= box->max.z)
            ground = std::max(ground, box->max.y);
    return ground;
}

bool LightFinder::sunny(Vec3 point, Vec3 to_sun) const {
    // The walls and the ceiling of the room stop nearly all the rays: look at them first.
    for (float far : {0.0f, 0.7f, 1.4f, 2.1f, 2.8f, 3.5f}) {
        const Vec3 at = point + to_sun * far;
        for (const Box* box : column(at.x, at.z))
            if (box->hit_by_ray(point, to_sun)) return false;
    }
    for (const auto* boxes : {&level_.boxes, &level_.outside, &level_.scenery})
        for (const Box& box : *boxes)
            if (!box.glass && box.hit_by_ray(point, to_sun)) return false;
    return true;
}

void LightFinder::find_bounces(Vec3 to_sun) {
    struct Patch {
        Vec3 sum, low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
        int count = 0;
    };
    std::set<std::tuple<int, int, int>> seen;
    const auto cell = [](float at, float size) { return static_cast<int>(std::floor(at / size)); };
    std::vector<RoomLight> bounces;
    for (const RoomLight& panel : lights_) {
        std::map<std::tuple<int, int>, Patch> patches;
        const float y = panel.center.y - 0.02f;
        for (int i = cell(panel.min.x, kSample); static_cast<float>(i) * kSample < panel.max.x; ++i) {
            for (int j = cell(panel.min.z, kSample); static_cast<float>(j) * kSample < panel.max.z; ++j) {
                const float x = (static_cast<float>(i) + 0.5f) * kSample, z = (static_cast<float>(j) + 0.5f) * kSample;
                // Neither in the walls nor in the next room.
                if (x < panel.min.x + kHalfWall || x > panel.max.x - kHalfWall || z < panel.min.z + kHalfWall ||
                    z > panel.max.z - kHalfWall)
                    continue;
                if (!seen.insert({i, j, cell(y, 0.5f)}).second) continue;  // another panel of the same room
                const Vec3 point{x, floor_under(x, y, z) + 0.01f, z};
                if (!sunny(point, to_sun)) continue;
                Patch& patch = patches[{cell(x, kPatch), cell(z, kPatch)}];
                patch.sum = patch.sum + point;
                ++patch.count;
                for (int axis = 0; axis < 3; ++axis) {
                    patch.low[axis] = std::min(patch.low[axis], point[axis]);
                    patch.high[axis] = std::max(patch.high[axis], point[axis]);
                }
            }
        }
        for (const auto& [place, patch] : patches) {
            RoomLight light = panel;
            light.kind = RoomLight::Kind::Bounce;
            light.center = patch.sum * (1 / static_cast<float>(patch.count));
            light.half_x = (patch.high.x - patch.low.x) / 2;
            light.half_z = (patch.high.z - patch.low.z) / 2;
            light.power = static_cast<float>(patch.count) * kSample * kSample;
            bounces.push_back(light);
        }
    }
    lights_.insert(lights_.end(), bounces.begin(), bounces.end());
}

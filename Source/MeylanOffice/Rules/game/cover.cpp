#include "game/cover.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kFar = 7.0f;         // metres, on foot
constexpr float kFromPlayer = 3.0f;  // never closer to the player
constexpr float kFromOthers = 0.9f;
constexpr std::size_t kLooks = 200;  // places tried at most
constexpr float kHead = 1.7f, kGun = 1.45f, kChest = 1.2f;   // standing
constexpr float kLowHead = 1.0f, kKnees = 0.45f;             // crouched
constexpr float kCorner = 0.8f;      // a desk is rather chosen than a corner so much further

float length(Vec3 v) { return std::sqrt(dot(v, v)); }

}  // namespace

std::optional<Cover> Cover::find(const NavGrid& grid, const std::vector<Box>& walls, int from, Vec3 eyes, float size,
                                 const std::vector<Vec3>& taken, Dice& dice) {
    const std::vector<NavGrid::Step> steps = grid.around(from, kFar);
    // Only the walls between these places and the player matter.
    Vec3 low = eyes, high = eyes;
    for (const NavGrid::Step& step : steps) {
        const Vec3 at = grid.position(step.point);
        for (int axis = 0; axis < 3; ++axis) {
            low[axis] = std::min(low[axis], at[axis]);
            high[axis] = std::max(high[axis], at[axis] + (axis == 1 ? kHead * size : 0));
        }
    }
    std::vector<const Box*> near;
    for (const Box& wall : walls)
        if (wall.max.x > low.x && wall.min.x < high.x && wall.max.y > low.y && wall.min.y < high.y && wall.max.z > low.z && wall.min.z < high.z)
            near.push_back(&wall);
    const auto hidden = [&](int point, float height) {
        const Vec3 way = grid.position(point) + Vec3{0, height * size, 0} - eyes;
        const float away = length(way);
        return std::any_of(near.begin(), near.end(), [&](const Box* wall) {
            const auto distance = wall->hit_by_ray(eyes, way * (1 / away));
            return distance && *distance < away;
        });
    };

    std::optional<std::size_t> best;
    float best_cost = 0;
    bool best_low = false;
    std::size_t looks = 0;
    for (std::size_t i = 0; i < steps.size() && looks < kLooks; i += 1 + i / 40) {  // fewer of them further
        if (best && steps[i].distance > best_cost) break;
        const Vec3 at = grid.position(steps[i].point);
        if (length(at + Vec3{0, kHead, 0} - eyes) < kFromPlayer) continue;
        if (std::any_of(taken.begin(), taken.end(), [&](Vec3 other) { return length(other - at) < kFromOthers; })) continue;
        ++looks;
        if (!hidden(steps[i].point, kKnees)) continue;  // most of the places in the open
        const bool standing = hidden(steps[i].point, kChest) && hidden(steps[i].point, kHead);
        const bool crouched = !standing && hidden(steps[i].point, kLowHead) && !hidden(steps[i].point, kGun);
        if (!standing && !crouched) continue;
        const float cost = steps[i].distance + (standing ? kCorner : 0) + dice.between(0, 1);
        if (best && cost >= best_cost) continue;
        best = i;
        best_cost = cost;
        best_low = crouched;
    }
    if (!best) return std::nullopt;

    Cover cover;
    cover.point_ = steps[*best].point;
    cover.low_ = best_low;
    for (int i = static_cast<int>(*best); i > 0; i = steps[static_cast<std::size_t>(i)].before) cover.way_in_.push_back(steps[static_cast<std::size_t>(i)].point);
    if (best_low) return cover;
    for (int i = steps[*best].before; i >= 0; i = steps[static_cast<std::size_t>(i)].before) {
        cover.way_out_.insert(cover.way_out_.begin(), steps[static_cast<std::size_t>(i)].point);
        if (!hidden(steps[static_cast<std::size_t>(i)].point, kGun)) return cover;
    }
    cover.way_out_.clear();  // hidden from the beginning
    return cover;
}

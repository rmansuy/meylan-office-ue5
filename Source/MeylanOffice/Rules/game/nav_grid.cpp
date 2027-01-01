#include "game/nav_grid.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <queue>
#include <tuple>
#include <unordered_set>
#include <utility>

namespace {

constexpr float kSpacing = 0.25f;
constexpr float kRadius = 0.3f;  // same size as the player
constexpr float kHeight = 1.8f;
constexpr float kStepHeight = 0.25f;
constexpr float kAround = 60.0f;  // without areas, how far the grid goes
constexpr float kNearest = 1.0f;  // how far nearest() looks

// The four sides first, then the corners between two of them.
constexpr int kSides[8][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};

using Cell = std::pair<int, int>;

int cell(float x) { return static_cast<int>(std::lround(x / kSpacing)); }

// Only the boxes above, below or around a cell matter for it.
std::map<Cell, std::vector<const Box*>> boxes_by_cell(const std::vector<Box>& boxes, const std::vector<Box>& areas) {
    std::map<Cell, std::vector<const Box*>> cells;
    for (const Box& area : areas)
        for (int x = cell(area.min.x); x <= cell(area.max.x); ++x)
            for (int z = cell(area.min.z); z <= cell(area.max.z); ++z) cells[{x, z}];
    for (const Box& box : boxes)
        for (const Box& area : areas)
            for (int x = std::max(cell(box.min.x - kRadius) - 1, cell(area.min.x)); x <= std::min(cell(box.max.x + kRadius) + 1, cell(area.max.x)); ++x)
                for (int z = std::max(cell(box.min.z - kRadius) - 1, cell(area.min.z)); z <= std::min(cell(box.max.z + kRadius) + 1, cell(area.max.z)); ++z) {
                    auto& here = cells[{x, z}];
                    if (here.empty() || here.back() != &box) here.push_back(&box);  // the areas may overlap
                }
    return cells;
}

// Height of the floor for someone coming from height y, if there is room to stand there.
std::optional<float> floor_at(const std::vector<const Box*>& boxes, float x, float z, float y) {
    const auto covers = [&](const Box& b) {
        return b.max.x > x - kRadius && b.min.x < x + kRadius && b.max.z > z - kRadius && b.min.z < z + kRadius;
    };
    float top = -std::numeric_limits<float>::infinity();
    for (const Box* box : boxes)
        if (covers(*box) && box->max.y <= y + kStepHeight) top = std::max(top, box->max.y);
    if (top < y - kStepHeight) return std::nullopt;
    for (const Box* box : boxes)
        if (covers(*box) && box->max.y > top && box->min.y < top + kHeight) return std::nullopt;
    return top;
}

}  // namespace

NavGrid::NavGrid(const std::vector<Box>& boxes, Vec3 start, const std::vector<Box>& areas) {
    const Vec3 around{kAround, 0, kAround};
    const auto cells = boxes_by_cell(boxes, areas.empty() ? std::vector<Box>{{start - around, start + around, {}}} : areas);
    // The points of a cell (one per storey), to find the ones already made.
    std::map<Cell, std::vector<int>> made;

    const auto point_at = [&](Cell c, float y) {
        const auto around = cells.find(c);
        if (around == cells.end()) return -1;
        const float x = static_cast<float>(c.first) * kSpacing, z = static_cast<float>(c.second) * kSpacing;
        const auto floor = floor_at(around->second, x, z, y);
        if (!floor) return -1;
        for (int point : made[c])
            if (std::abs(position(point).y - *floor) < 0.01f) return point;
        const int point = static_cast<int>(points_.size());
        points_.push_back({{x, *floor, z}, {}});
        points_.back().neighbours.fill(-1);
        made[c].push_back(point);
        return point;
    };

    if (point_at({cell(start.x), cell(start.z)}, start.y) < 0) return;
    for (std::size_t i = 0; i < points_.size(); ++i) {  // grows while it is read
        const Vec3 here = points_[i].position;
        const Cell c{cell(here.x), cell(here.z)};
        std::array<int, 8> found{};
        for (int side = 0; side < 8; ++side) {
            // A corner is cut only if both ways around it are free.
            const bool free = side < 4 || (found[static_cast<std::size_t>(side - 4)] >= 0 &&
                                           found[static_cast<std::size_t>((side - 3) % 4)] >= 0);
            found[static_cast<std::size_t>(side)] =
                free ? point_at({c.first + kSides[side][0], c.second + kSides[side][1]}, here.y) : -1;
        }
        points_[i].neighbours = found;
    }
}

int NavGrid::nearest(Vec3 position) const {
    int best = -1;
    float best_distance = kNearest;
    for (std::size_t i = 0; i < points_.size(); ++i) {
        const Vec3 d = points_[i].position - position;
        const float distance = std::sqrt(dot(d, d));
        if (distance < best_distance) {
            best_distance = distance;
            best = static_cast<int>(i);
        }
    }
    return best;
}

NavGrid::Field NavGrid::distances_to(int goal) const {
    Field field(points_.size(), std::numeric_limits<float>::infinity());
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    field[static_cast<std::size_t>(goal)] = 0;
    queue.push({0.0f, goal});
    while (!queue.empty()) {
        const auto [distance, point] = queue.top();
        queue.pop();
        if (distance > field[static_cast<std::size_t>(point)]) continue;
        const auto& neighbours = points_[static_cast<std::size_t>(point)].neighbours;
        for (std::size_t side = 0; side < neighbours.size(); ++side) {
            if (neighbours[side] < 0) continue;
            const float further = distance + kSpacing * (side < 4 ? 1.0f : std::sqrt(2.0f));
            float& known = field[static_cast<std::size_t>(neighbours[side])];
            if (further >= known) continue;
            known = further;
            queue.push({further, neighbours[side]});
        }
    }
    return field;
}

std::vector<NavGrid::Step> NavGrid::around(int from, float reach) const {
    std::vector<Step> steps;
    std::unordered_set<int> done;
    using Entry = std::tuple<float, int, int>;  // the distance, the point, and the step before it
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    queue.push({0.0f, from, -1});
    while (!queue.empty()) {
        const auto [distance, point, before] = queue.top();
        queue.pop();
        if (!done.insert(point).second) continue;
        const int step = static_cast<int>(steps.size());
        steps.push_back({point, before, distance});
        const auto& neighbours = points_[static_cast<std::size_t>(point)].neighbours;
        for (std::size_t side = 0; side < neighbours.size(); ++side) {
            const float further = distance + kSpacing * (side < 4 ? 1.0f : std::sqrt(2.0f));
            if (neighbours[side] >= 0 && further <= reach && !done.contains(neighbours[side])) queue.push({further, neighbours[side], step});
        }
    }
    return steps;
}

int NavGrid::next(int point, const Field& field) const {
    int best = point;
    for (int neighbour : points_[static_cast<std::size_t>(point)].neighbours)
        if (neighbour >= 0 && field[static_cast<std::size_t>(neighbour)] < field[static_cast<std::size_t>(best)])
            best = neighbour;
    return best;
}

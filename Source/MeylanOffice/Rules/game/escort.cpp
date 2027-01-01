#include "game/escort.h"

#include <array>
#include <cmath>

namespace {

// Metres ahead, then to the right. Ahead is the threat, or where the kidnapper goes.
struct Spot {
    float ahead, aside;
};
constexpr std::array<Spot, 8> kShield{{{1.3f, 0}, {1.2f, 0.75f}, {1.2f, -0.75f}, {0.3f, 1.5f}, {0.3f, -1.5f}, {2.4f, 1.1f}, {2.4f, -1.1f}, {-1.3f, 0}}};
constexpr std::array<Spot, 8> kAllAround{{{2.0f, 0}, {-1.5f, 0}, {0.2f, 1.4f}, {0.2f, -1.4f}, {2.8f, 1.0f}, {-2.3f, 0.9f}, {2.8f, -1.0f}, {-2.3f, -0.9f}}};
constexpr float kFurthest = 3.5f;  // metres, from the kidnapper
constexpr float kElbows = 0.6f;    // between two of them

}  // namespace

Vec3 Escort::place(const Character& kidnapper, int rank, std::optional<Vec3> threat) {
    Vec3 ahead{std::sin(kidnapper.yaw()), 0, -std::cos(kidnapper.yaw())};
    if (threat) {
        const Vec3 way = *threat - kidnapper.feet();
        const float far = std::hypot(way.x, way.z);
        if (far > 0.5f) ahead = {way.x / far, 0, way.z / far};
    }
    const Vec3 right{-ahead.z, 0, ahead.x};
    const auto& spots = threat ? kShield : kAllAround;
    const Spot& spot = spots[static_cast<std::size_t>(rank) % spots.size()];
    return kidnapper.feet() + ahead * spot.ahead + right * spot.aside;
}

std::vector<int> Escort::way(const NavGrid& grid, int from, const Character& kidnapper, Vec3 place, const std::vector<int>& taken) {
    // On foot from the kidnapper: never on the other side of a wall.
    int goal = -1;
    float best = 1e9f;
    for (const NavGrid::Step& step : grid.around(kidnapper.point(), kFurthest)) {
        const Vec3 at = grid.position(step.point), away = at - place;
        float cost = dot(away, away);
        for (int other : taken) {
            const Vec3 gap = grid.position(other) - at;
            if (dot(gap, gap) < kElbows * kElbows) cost += 4;
        }
        if (cost < best) best = cost, goal = step.point;
    }
    std::vector<int> points;
    const std::vector<NavGrid::Step> steps = grid.around(from, kAround + kFurthest);
    for (std::size_t i = 0; i < steps.size(); ++i) {
        if (steps[i].point != goal) continue;
        for (int at = static_cast<int>(i); steps[static_cast<std::size_t>(at)].before >= 0; at = steps[static_cast<std::size_t>(at)].before) points.push_back(steps[static_cast<std::size_t>(at)].point);
        break;
    }
    return points;
}

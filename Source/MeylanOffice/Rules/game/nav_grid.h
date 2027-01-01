#pragma once

#include <array>
#include <vector>

#include "core/vec3.h"
#include "game/box.h"

// Where a character can walk: a grid of points on the floors and the stairs, linked to
// their neighbours. Covers everything that can be reached on foot from a first place.
class NavGrid {
public:
    // For each point, the walking distance to a goal, in metres.
    using Field = std::vector<float>;

    // areas: where characters may go, seen from above; if there is none, everywhere around the start.
    NavGrid(const std::vector<Box>& boxes, Vec3 start, const std::vector<Box>& areas = {});

    int nearest(Vec3 position) const;  // the closest point on the same floor, or -1
    Vec3 position(int point) const { return points_[static_cast<std::size_t>(point)].position; }
    std::size_t size() const { return points_.size(); }

    Field distances_to(int goal) const;
    // The points at most so far on foot, the closest first.
    struct Step {
        int point;
        int before;  // where to come from, in the same list; -1 for the first one
        float distance;
    };
    std::vector<Step> around(int from, float reach) const;
    // The neighbour that leads to the goal of the field; the point itself once arrived.
    int next(int point, const Field& field) const;

private:
    struct Point {
        Vec3 position;
        std::array<int, 8> neighbours;  // -1: none
    };

    std::vector<Point> points_;
};

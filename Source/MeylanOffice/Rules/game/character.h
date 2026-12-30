#pragma once

#include <optional>

#include "core/vec3.h"
#include "game/nav_grid.h"

// Somebody who walks by themself: Lolo or a hacker.
class Character {
public:
    Character() = default;
    Character(const NavGrid& grid, int point, float yaw = 0);

    // Follows the field. Returns true once at its goal.
    bool walk(const NavGrid& grid, const NavGrid::Field& field, float distance);
    void look_at(Vec3 place);
    void look_to(float yaw) { yaw_ = yaw; }

    // Distance along the ray to the head or to the body, if the ray hits them. size: 1 for somebody
    // of 1.85 m.
    std::optional<float> head_hit(Vec3 origin, Vec3 direction, float size = 1) const;
    std::optional<float> body_hit(Vec3 origin, Vec3 direction, float size = 1) const;

    Vec3 feet() const { return feet_; }
    int point() const { return point_; }        // of the grid, where they are or are going to
    float yaw() const { return yaw_; }
    float walked() const { return walked_; }    // in metres, to move the legs

private:
    Vec3 feet_;
    int point_ = 0;
    float yaw_ = 0;
    float walked_ = 0;
};

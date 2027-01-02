#pragma once

#include <optional>
#include <vector>

#include "core/vec3.h"
#include "game/nav_grid.h"

class Archive;

// Somebody who walks by themself: Lolo or a hacker.
class Character {
public:
    Character() = default;
    Character(const NavGrid& grid, int point, float yaw = 0);

    // Follows the field. Returns true once at its goal.
    bool walk(const NavGrid& grid, const NavGrid::Field& field, float distance);
    // Goes from point to point, the next one last, and takes them off the list. Returns true once at the end.
    bool follow(const NavGrid& grid, std::vector<int>& points, float distance);
    void look_at(Vec3 place);
    void look_to(float yaw) { yaw_ = yaw; }

    // Distance along the ray to the head or to the body, if the ray hits them. size: 1 for somebody
    // of 1.85 m. lower: how much lower the head is, in metres, when they crouch.
    std::optional<float> head_hit(Vec3 origin, Vec3 direction, float size = 1, float lower = 0) const;
    std::optional<float> body_hit(Vec3 origin, Vec3 direction, float size = 1, float lower = 0) const;

    Vec3 feet() const { return feet_; }
    int point() const { return point_; }        // of the grid, where they are or are going to
    float yaw() const { return yaw_; }
    float walked() const { return walked_; }    // in metres, to move the legs

    void stand_near(int point) { point_ = point; }  // of the grid: for somebody who does not walk by themself
    void put(Vec3 feet, float yaw) { feet_ = feet, yaw_ = yaw; }  // somebody of a game on another computer
    void sync(Archive& data);  // without where they go

private:
    template <typename Next>
    bool go(const NavGrid& grid, float distance, Next next);  // next: the point after this one, or itself at the end

    Vec3 feet_;
    int point_ = 0;
    float yaw_ = 0;
    float walked_ = 0;
};

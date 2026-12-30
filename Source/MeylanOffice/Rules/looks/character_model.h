#pragma once

#include <optional>
#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/mission.h"

// The look of the characters: boxes with round edges and balls around the feet, looking towards -Z, and the matrix
// that puts them in the office.
class CharacterModel {
public:
    static CharacterModel hacker(const Hacker& hacker);
    static CharacterModel lolo(const Lolo& lolo, bool carried, bool with_picture);

    const std::vector<Box>& boxes() const { return boxes_; }
    // The head whose front shows the picture of the face, if there is one.
    const std::optional<Box>& face() const { return face_; }
    const Mat4& placement() const { return placement_; }

private:
    void add(Vec3 center, Vec3 size, Vec3 color, Surface surface = {}, float round = 0);  // round: radius of the edges
    void add_ball(Vec3 center, float size, Vec3 color);
    void add_legs(float swing, Vec3 trousers, Vec3 shoes);

    std::vector<Box> boxes_;
    float lowered_ = 0;  // metres: crouched, the legs bent
    std::optional<Box> face_;
    Mat4 placement_;
};

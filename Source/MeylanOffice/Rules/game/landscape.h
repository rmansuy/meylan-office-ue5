#pragma once

#include <vector>

#include "core/vec3.h"

// The land around the place of the game, made of triangles: flat near the middle, then hills,
// forests and mountains with snow, lower along a valley that goes from the south-west to the
// north-east. Only drawn: nobody walks there. Its colors depend on the height and the slope:
// they are chosen where it is drawn.
class Landscape {
public:
    struct Mesh {
        std::vector<Vec3> places, normals;
        std::vector<float> open;     // 0 at the bottom of a ravine, 0.5 on a slope, 1 on a ridge
        std::vector<float> woods;    // 1 where trees grow
        std::vector<int> triangles;  // three numbers of places for each
    };

    struct Tree {
        Vec3 foot;
        float tall;  // metres
    };

    // middle: on the ground. flat: how far the ground stays flat around it, in metres.
    Landscape(Vec3 middle, float flat) : middle_(middle), flat_(flat) {}

    float height(float x, float z) const;  // above the ground of the middle, at this place of the level
    Mesh mesh() const;                     // from the end of the flat ground to kFar

    // The trees near enough to be seen one by one, up to kTrees; further, woods is only a color.
    std::vector<Tree> trees() const;

    static constexpr float kFar = 3200;  // metres
    static constexpr float kTrees = 540;

private:
    float woods(float x, float z) const;

    Vec3 middle_;
    float flat_;
};

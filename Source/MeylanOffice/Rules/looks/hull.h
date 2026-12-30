#pragma once

#include <utility>
#include <vector>

#include "core/vec3.h"

// A smooth body that goes along z through sections: rounded rectangles of any size, as the
// fuselage of a helicopter.
class Hull {
public:
    struct Section {
        float along;       // z
        float up;          // y of its middle
        float wide, high;  // halves
    };

    explicit Hull(std::vector<Section> sections) : sections_(std::move(sections)) {}  // two or more, by growing along

    float begin() const { return sections_.front().along; }
    float end() const { return sections_.back().along; }

    // A point of its skin. angle in radians: 0 on the right (+x), a quarter turn at the top.
    Vec3 skin(float along, float angle) const;
    Vec3 out(float along, float angle) const;  // the way out of the body there, of length 1

private:
    Section at(float along) const;

    std::vector<Section> sections_;
};

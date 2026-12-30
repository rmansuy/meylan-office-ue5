#pragma once

#include <string>

#include "core/vec3.h"

// A text written flat on the floor, such as the name of a room.
struct Label {
    std::string text;  // UTF-8, may have several lines
    Vec3 position;     // middle of the text
    float yaw = 0;     // the text is upright for someone looking this way
    float size = 0;    // height of a capital letter, in metres
    Vec3 color;
};

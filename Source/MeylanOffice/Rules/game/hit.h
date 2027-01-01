#pragma once

#include <optional>

#include "core/vec3.h"
#include "game/box.h"

enum class HitKind { Dust, Metal, Wood, Earth, Glass, Hacker };

// Where a bullet ends, or goes through a window.
struct Hit {
    Vec3 place;
    Vec3 out;        // away from the surface, of length 1
    Vec3 direction;  // of the bullet
    HitKind kind = HitKind::Dust;
    Vec3 color;      // of what is hit
    std::optional<Box> pane = {};  // the window that breaks

    // On the side of the box where this place is.
    static Hit on(const Box& box, Vec3 place, Vec3 direction);
};

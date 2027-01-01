#pragma once

#include <vector>

#include "core/vec3.h"
#include "game/gunshot.h"
#include "game/hit.h"

class Archive;

// What only lasts one frame, to see and to hear it on the other computers.
struct Events {
    std::vector<Hit> hits, stray;
    std::vector<Gunshot> gunfire;
    std::vector<Vec3> blasts;
    bool punched = false;  // Lolo strikes

    void add(const Events& more);
    void sync(Archive& data);
};

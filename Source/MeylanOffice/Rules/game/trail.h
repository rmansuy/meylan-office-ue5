#pragma once

#include <deque>

#include "core/vec3.h"

// Where somebody was during the last moments. What a player sees on another computer is a little late: their shot
// must hit what they see, not where the other one has gone since.
class Trail {
public:
    static constexpr float kLasts = 0.4f;  // seconds: nobody can shoot further in the past

    void remember(float time, Vec3 place);
    void forget() { steps_.clear(); }
    Vec3 at(float time, Vec3 now) const;  // now: where they are, when nothing is known

private:
    struct Step {
        float time;
        Vec3 place;
    };
    std::deque<Step> steps_;  // the oldest first
};

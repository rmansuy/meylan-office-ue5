#include "game/trail.h"

#include <algorithm>

void Trail::remember(float time, Vec3 place) {
    if (!steps_.empty() && time <= steps_.back().time) return;
    steps_.push_back({time, place});
    while (steps_.size() > 2 && steps_[1].time < time - kLasts) steps_.pop_front();
}

Vec3 Trail::at(float time, Vec3 now) const {
    if (steps_.empty() || time >= steps_.back().time) return now;
    time = std::max(time, steps_.back().time - kLasts);
    for (std::size_t i = steps_.size(); i-- > 1;) {
        const Step &before = steps_[i - 1], &after = steps_[i];
        if (before.time > time) continue;
        return before.place + (after.place - before.place) * ((time - before.time) / (after.time - before.time));
    }
    return steps_.front().place;
}

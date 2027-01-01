#pragma once

// How much one bullet hurts: all of it up to `near`, then less and less until `far`.
struct Damage {
    int body;
    int head;
    float near = 1000;  // metres
    float far = 1000;
    bool severs = false;  // the last blow takes the head off

    int at(float distance, bool in_head) const;
};

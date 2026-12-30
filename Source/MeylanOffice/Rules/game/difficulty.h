#pragma once

enum class Difficulty { Easy, Normal, Hard, Count };

// What the difficulty changes. The other numbers of the rules are the ones of Normal.
struct DifficultySpec {
    const char* name;
    float wounds;  // how much a shot of the hackers hurts the player
    float aiming;  // how long they aim before
    float speed;   // how fast they walk

    static const DifficultySpec& of(Difficulty difficulty);
};

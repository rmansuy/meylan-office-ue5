#pragma once

enum class HackerKind { Regular, Runner, Brute, Boss, Count };

// What makes one kind of hacker different from the others.
struct HackerSpec {
    const char* name;
    int health;
    float speed;     // times the one of a regular hacker
    float size;      // times the one of a regular hacker
    float struggle;  // seconds to hold Lolo before carrying them
    float carrying;  // metres per second, with Lolo on the shoulder
    float stun;      // how much a punch of Lolo stops them: 1 for a regular hacker, 0 not at all
    int grip;        // the damage that makes them drop Lolo
    float steps;     // how loud they walk
    float careful;   // how often they run for cover, after shooting or when they are hit: 1 always, 0 never

    static const HackerSpec& of(HackerKind kind);
};

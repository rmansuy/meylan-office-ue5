#pragma once

#include <optional>

#include "core/camera.h"
#include "core/vec3.h"
#include "game/level.h"

// What is seen once the game is won: the player and Lolo leave on a motorbike, towards the moon.
// The times follow the recording of the motor, see tools/make_ride.py.
class Ride {
public:
    Ride() = default;
    explicit Ride(const Level& level);  // on the road the truck comes by; without one, there is no ride

    void update(float dt);  // while the game is won

    bool coming() const { return road_ && won_ > 0; }          // true as soon as the game is won
    bool on() const { return road_ && won_ >= kMessage; }      // the picture shows it
    bool begins() const { return begins_; }                    // during this update
    bool over() const { return time() >= kEnd; }               // it is far away: the words of the end
    float time() const { return won_ - kMessage; }             // seconds since it is seen
    Vec3 place() const;                                        // of the motorbike, on the ground
    float yaw() const;
    float rolled() const;                                      // metres since the beginning
    Camera camera() const;

    static constexpr float kMessage = 4.0f;  // seconds to read that the game is won
    static constexpr float kLeaves = 5.5f;   // the motor runs before that, then they go
    static constexpr float kEnd = 17.0f;

private:
    std::optional<Vec3> road_;  // where the motorbike waits
    float won_ = 0;
    bool begins_ = false;
};

#pragma once

#include <optional>
#include <vector>

#include "core/vec3.h"
#include "game/box.h"

class Archive;

// The truck of the hackers: comes along its path, parks, then goes back the same way in reverse.
class Truck {
public:
    enum class State { Away, Arriving, Parked, Leaving };

    static constexpr Vec3 kSize{2.1f, 2.85f, 6.0f};  // the front looks towards -Z

    Truck() = default;
    // The corners of the way on the ground, the last one is where it parks: it must get there
    // straight along an axis. Throws std::runtime_error.
    explicit Truck(const std::vector<Vec3>& corners);

    void come();
    void park();  // it is there since a long time
    void leave();
    void update(float dt);

    State state() const { return state_; }
    Vec3 place() const;  // the middle, on the ground
    float yaw() const;
    float speed() const { return speed_; }  // metres per second, always positive
    float rolled() const { return distance_; }  // metres from the beginning of its way
    float doors() const { return doors_; }  // at the back: 0 closed, 1 open

    Vec3 way_in() const;                // on the ground behind the doors, once parked
    Box parked() const;                 // the room it takes once parked
    // Out of the truck, for somebody whose feet are here with this much room around.
    Vec3 push_out(Vec3 feet, float radius) const;
    std::optional<float> hit_by_ray(Vec3 origin, Vec3 direction) const;
    void sync(Archive& data);  // to copy it on another computer
    void put(float rolled) { distance_ = rolled; }  // between two packets

private:
    Vec3 at(float distance) const;
    Vec3 from_truck(Vec3 way) const;  // turned: x to its right, z to its back

    std::vector<Vec3> way_;       // the path, with round corners
    std::vector<float> lengths_;  // from the beginning to each point of way_
    State state_ = State::Away;
    float distance_ = 0;
    float speed_ = 0;
    float doors_ = 0;
};

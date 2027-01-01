#pragma once

#include "core/vec3.h"

class Archive;

// How the player comes: on the side of a helicopter, then under a parachute, down to the ground.
class Arrival {
public:
    enum class Phase { Aboard, Falling, Gliding, Landed };

    Arrival() = default;  // already there
    // landing: where the feet touch the ground if the player does not steer; yaw: which way the
    // helicopter flies; height: of the jump, in metres.
    Arrival(Vec3 landing, float yaw, float height);

    void update(float dt);
    void land();

    Phase phase() const { return phase_; }
    bool flying() const { return phase_ != Phase::Landed; }

    Vec3 seat() const;  // the feet of the player, while aboard
    // The speed of the player once in the air. steering: wanted by the player, on the ground plane.
    Vec3 velocity(Vec3 steering, bool faster) const;

    bool helicopter_here() const { return helicopter_time_ < kHelicopterStays; }
    Vec3 helicopter() const;  // the middle of the cabin
    float yaw() const { return yaw_; }
    float rotor() const { return helicopter_time_ * 25; }  // radians
    float canopy() const { return canopy_; }  // of the parachute: 0 folded, 1 open
    void sync(Archive& data);  // to copy it on another computer

private:
    static constexpr float kHelicopterStays = 16;  // seconds

    Phase phase_ = Phase::Landed;
    Vec3 jump_;   // where the feet leave the helicopter
    Vec3 ahead_;
    Vec3 drift_;  // under the parachute, metres per second
    float yaw_ = 0;
    float phase_time_ = 0;
    float helicopter_time_ = kHelicopterStays;
    float canopy_ = 0;
};

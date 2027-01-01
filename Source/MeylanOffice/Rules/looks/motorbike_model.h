#pragma once

#include <memory>
#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/level.h"
#include "game/ride.h"

// A long motorbike with a high handlebar and a motor with two cylinders, looking towards -Z, the wheels on the ground.
class MotorbikeModel {
public:
    struct Part {
        Mat4 placement;
        std::vector<Box> boxes;
        std::shared_ptr<const std::vector<ModelVertex>> triangles;
    };
    // Where the body of someone who sits on it is, in the space of the motorbike; the left is the same as the right, mirrored.
    struct Seat {
        Vec3 hips, hand, foot;
        float lean;  // radians forwards
    };

    explicit MotorbikeModel(const Ride& ride);

    const std::vector<Part>& parts() const { return parts_; }

    static Mat4 place(const Ride& ride);
    static const Seat& front();  // the one who drives
    static const Seat& back();   // Lolo, who holds the one in front
    static Vec3 headlight();

private:
    std::vector<Part> parts_;
};

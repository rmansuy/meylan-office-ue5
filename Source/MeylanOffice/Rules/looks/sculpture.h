#pragma once

#include <vector>

#include "core/vec3.h"
#include "game/level.h"
#include "looks/hull.h"

// Curved things made of triangles, where boxes are not enough: the body and the wheels of a truck.
class Sculpture {
public:
    struct Paint {
        Vec3 color;
        Surface surface;
    };
    struct Point {
        float along, up;  // z and y
    };

    // A side view as wide as the thing, with softened edges. width: half of it at the bottom of
    // the outline; narrower: how much it loses for each metre upwards.
    void extrude(const std::vector<Point>& outline, float width, float narrower, float bevel, const Paint& paint);
    // Turned around the x axis: along is the place on the axis, up the distance to it. From the left to the right.
    void turn(const std::vector<Point>& profile, Vec3 middle, const Paint& paint, int sides = 40);
    // A piece of the skin of a body, or all of it, this far above it. Angles in radians, see Hull.
    void cover(const Hull& hull, float from, float to, float low, float high, float above, const Paint& paint);
    // A round tube along these points, closed at both ends.
    void pipe(const std::vector<Vec3>& path, float radius, const Paint& paint);
    // A flat plate with these corners, in order around it, that is seen from this side.
    void plate(const std::vector<Vec3>& corners, Vec3 from, const Paint& paint);

    // The same outline with this corner made round.
    static std::vector<Point> rounded(std::vector<Point> outline, std::size_t corner, float radius);
    // Half a circle of an outline, above a wheel, from the front (small along) to the back or the other way.
    static std::vector<Point> arch(Point middle, float radius, bool backwards);

    const std::vector<ModelVertex>& triangles() const { return triangles_; }

private:
    void triangle(const ModelVertex& a, const ModelVertex& b, const ModelVertex& c);
    void strip(const ModelVertex& a, const ModelVertex& b, const ModelVertex& c, const ModelVertex& d);

    std::vector<ModelVertex> triangles_;
};

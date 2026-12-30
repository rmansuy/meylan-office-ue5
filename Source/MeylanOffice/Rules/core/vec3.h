#pragma once

// A point, a direction, a size or a color. Distances are in metres, Y is up.

struct Vec3 {
    float x = 0, y = 0, z = 0;

    // Access by axis: 0 = x, 1 = y, 2 = z.
    float& operator[](int axis);
    float operator[](int axis) const;
};

Vec3 operator+(Vec3 a, Vec3 b);
Vec3 operator-(Vec3 a, Vec3 b);
Vec3 operator*(Vec3 a, float k);
float dot(Vec3 a, Vec3 b);
Vec3 cross(Vec3 a, Vec3 b);
Vec3 normalize(Vec3 v);

#include "looks/truck_model.h"

namespace {

constexpr Vec3 kGreen{0.25f, 1.00f, 0.35f}, kWhite{0.95f, 0.95f, 0.90f};
constexpr float kDoorOpen = 1.9f;                  // radians
constexpr float kHinge = 1.003f, kBack = 2.85f;    // of the doors
constexpr float kWheel = 0.3563f;                  // radius
constexpr float kPi = 3.14159265f;

Box block(Vec3 center, Vec3 size, Vec3 color, const Surface& surface) { return {center - size * 0.5f, center + size * 0.5f, color, false, surface}; }

std::vector<Box> painted() {
    std::vector<Box> all;
    for (float side : {-1.0f, 1.0f}) {
        // The prompt of a terminal: ">_", read from the outside.
        const Surface paint{0.5f, 0};
        const float x = side * 1.050f, back = side > 0 ? 1.0f : -1.0f;
        constexpr float kDot = 0.16f, kTop = 2.20f, kMiddle = 0.75f;
        for (int i = 0; i < 5; ++i) {
            const float along = static_cast<float>(i < 3 ? i : 4 - i), up = kTop - static_cast<float>(i) * kDot;
            all.push_back(block({x, up, kMiddle + back * (0.45f - along * kDot)}, {0.006f, kDot, kDot}, kGreen, paint));
        }
        all.push_back(block({x, kTop - 4 * kDot, kMiddle - back * 0.25f}, {0.006f, 0.10f, 0.52f}, kGreen, paint));
        all.push_back(block({side * 0.74f, 0.91f, -2.800f}, {0.15f, 0.12f, 0.02f}, kWhite, {0.08f, 0, Relief::None, Glow::Led}));
    }
    return all;
}

}  // namespace

TruckModel::TruckModel(const Truck& truck) {
    if (truck.state() == Truck::State::Away) return;
    static const std::vector<Box> kPainted = painted();
    const Mat4 place = translation(truck.place()) * rotation_y(truck.yaw());
    parts_.push_back({place, kPainted});
    meshes_.push_back({place, "Cars/truck/SM_body"});
    for (float side : {-1.0f, 1.0f}) {
        meshes_.push_back({place * translation({side * kHinge, 0, kBack}) * rotation_y(-side * kDoorOpen * truck.doors()),
                           side > 0 ? "Cars/truck/SM_door_right" : "Cars/truck/SM_door_left"});
        // The same wheels, turned around for the left side.
        const Mat4 facing = side > 0 ? translation({}) : rotation_y(kPi);
        const Mat4 rolled = facing * rotation_x(-side * truck.rolled() / kWheel);
        meshes_.push_back({place * translation({side * 0.910f, kWheel, -1.8725f}) * rolled, "Cars/truck/SM_wheel_front"});
        meshes_.push_back({place * translation({side * 0.886f, kWheel, 1.4723f}) * rolled, "Cars/truck/SM_wheel_back"});
    }
}

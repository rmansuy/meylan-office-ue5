#include "game/ride.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kEast = 1.5707963f;
constexpr float kFaster = 3.0f;      // metres per second, each second
constexpr float kFastest = 9.0f;     // metres per second
constexpr float kRoadEnd = 178.0f;   // metres to the east: the road stops a little further
constexpr float kLane = 1.2f;        // on the right of the road
constexpr float kFades = 1.8f;       // seconds before it is dark
constexpr float kBlack = 1.0f;       // seconds: the motor is heard before the motorbike is seen
constexpr float kShows = 2.0f;       // seconds before all is seen again
constexpr float kSecondView = 0.9f;  // seconds after they leave

float smooth(float from, float to, float value) {
    const float part = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

Camera towards(Vec3 from, Vec3 to) {
    const Vec3 way = to - from;
    return {from, std::atan2(way.x, -way.z), std::atan2(way.y, std::hypot(way.x, way.z))};
}

}  // namespace

Ride::Ride(const Level& level) {
    if (level.truck_path.size() > 1) road_ = level.truck_path[1] + Vec3{-4, 0, kLane};
}

void Ride::update(float dt) {
    if (!road_) return;
    const bool before = on();
    won_ += dt;
    begins_ = on() && !before;
}

float Ride::rolled() const {
    const float since = std::max(0.0f, time() - kLeaves), growing = kFastest / kFaster;
    const float far = since < growing ? kFaster * since * since / 2 : kFastest * (since - growing / 2);
    return road_ ? std::min(far, kRoadEnd - road_->x) : 0;
}

Vec3 Ride::place() const { return road_.value_or(Vec3{}) + Vec3{rolled(), 0, 0}; }

float Ride::yaw() const { return kEast; }

float Ride::dark() const {
    if (!coming()) return 0;
    return on() ? 1 - smooth(kBlack, kBlack + kShows, time()) : smooth(-kFades, 0, time());
}

Camera Ride::camera() const {
    const Vec3 start = road_.value_or(Vec3{});
    if (time() < kLeaves + kSecondView) {
        // In front of them, low, slowly coming closer.
        const float closer = smooth(0, kLeaves + kSecondView, time());
        return towards(start + Vec3{2.9f - 0.7f * closer, 0.80f + 0.30f * closer, 1.75f - 0.25f * closer}, start + Vec3{0.05f, 0.92f, 0});
    }
    // From the other lane: they come, pass, and go away under the moon.
    const Vec3 from = start + Vec3{17, 1.15f, -2.6f};
    Camera eyes = towards(from, place() + Vec3{0, 1.0f, 0});
    eyes.pitch += 0.20f * smooth(6, 50, rolled() - 17);
    return eyes;
}

#include "looks/title_view.h"

#include <cmath>

namespace {

constexpr Vec3 kMiddle{0, 5, 0};  // of the building
constexpr float kFar = 46;
constexpr float kHigh = 17;
constexpr float kSpeed = 0.03f;   // radians per second
constexpr float kFirst = -0.75f;  // the side of the car park and of the mountains
constexpr float kAside = 0.12f;   // the building is on the right of the words

}  // namespace

Camera TitleView::camera(float seconds) {
    const float angle = kFirst + kSpeed * seconds;
    const Vec3 place = kMiddle + Vec3{std::sin(angle) * kFar, kHigh, -std::cos(angle) * kFar};
    const Vec3 way = kMiddle - place;
    return {place, std::atan2(way.x, -way.z) - kAside, std::atan2(way.y, std::hypot(way.x, way.z)) + 0.05f};
}

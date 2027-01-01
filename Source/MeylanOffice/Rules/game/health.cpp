#include "game/health.h"

#include <algorithm>

namespace {

constexpr float kBeforeHealing = 4.0f;  // seconds
constexpr float kHealing = 25.0f;       // per second
constexpr float kPainTime = 0.9f;       // seconds

}  // namespace

void Health::update(float dt) {
    pain_ = std::max(0.0f, pain_ - dt / kPainTime);
    if (down()) return;
    calm_ += dt;
    if (calm_ > kBeforeHealing) left_ = std::min(kFull, left_ + kHealing * dt);
}

void Health::hurt(int damage, Vec3 from) {
    if (down()) return;
    left_ = std::max(0.0f, left_ - static_cast<float>(damage));
    pain_ = 1;
    calm_ = 0;
    from_ = from;
    ++wounds_;
}

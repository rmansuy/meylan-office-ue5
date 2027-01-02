#include "game/health.h"

#include <algorithm>

#include "game/archive.h"

namespace {

constexpr float kBeforeHealing = 4.0f;  // seconds
constexpr float kHealing = 25.0f;       // per second
constexpr float kPainTime = 0.9f;       // seconds

}  // namespace

void Health::update(float dt) {
    pain_ = std::max(0.0f, pain_ - dt / kPainTime);
    if (down()) return;
    calm_ += dt;
    if (calm_ > kBeforeHealing && left_ < kAlone) left_ = std::min(kAlone, left_ + kHealing * dt);
}

void Health::hurt(int damage, Vec3 from) {
    if (down()) return;
    const float stopped = std::min(vest_, static_cast<float>(damage));
    vest_ -= stopped;
    left_ = std::max(0.0f, left_ - static_cast<float>(damage) + stopped);
    pain_ = 1;
    calm_ = 0;
    from_ = from;
    ++wounds_;
}

void Health::heal() {
    if (!down()) left_ = kFull;
}

void Health::rise(float left) {
    left_ = left;
    pain_ = calm_ = 0;
}

void Health::put_on_vest() {
    if (!down()) vest_ = kVest;
}

void Health::sync(Archive& data) {
    data.sync(left_);
    data.sync(vest_);
    data.sync(pain_);
    data.sync(calm_);
    data.sync(from_);
    data.sync(wounds_);
}

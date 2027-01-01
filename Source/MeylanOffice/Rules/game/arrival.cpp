#include "game/arrival.h"

#include <algorithm>
#include <cmath>

#include "game/archive.h"

namespace {

constexpr float kAboard = 3.0f;   // seconds
constexpr float kFlight = 9.0f;   // of the helicopter, metres per second
constexpr float kLeaving = 5.0f;  // how fast it speeds up afterwards
constexpr float kFall = 0.9f;     // seconds before the parachute opens
constexpr float kGravity = 9.0f;
constexpr float kSinking = 3.2f;  // under the parachute, metres per second
constexpr float kSinkingFast = 8.0f;
constexpr float kDrift = 16.0f;   // metres, from the jump to the landing
constexpr float kOpening = 0.7f;  // seconds
constexpr float kFolding = 1.2f;
constexpr Vec3 kCabin{-1.45f, 1.25f, 0};  // from the feet on the right skid, looking towards -Z

}  // namespace

Arrival::Arrival(Vec3 landing, float yaw, float height)
    : phase_(Phase::Aboard), ahead_{std::sin(yaw), 0, -std::cos(yaw)}, yaw_(yaw), helicopter_time_(0) {
    jump_ = landing - ahead_ * kDrift + Vec3{0, height, 0};
    const float fallen = kGravity * kFall * kFall / 2;
    drift_ = ahead_ * (kDrift / (kFall + std::max(height - fallen, 1.0f) / kSinking));
}

void Arrival::update(float dt) {
    if (helicopter_here()) helicopter_time_ += dt;
    phase_time_ += dt;
    const bool open = phase_ == Phase::Gliding;
    canopy_ = std::clamp(canopy_ + (open ? dt / kOpening : -dt / kFolding), 0.0f, 1.0f);
    if (phase_ == Phase::Aboard && phase_time_ >= kAboard) {
        phase_ = Phase::Falling;
        phase_time_ = 0;
    } else if (phase_ == Phase::Falling && phase_time_ >= kFall) {
        phase_ = Phase::Gliding;
    }
}

void Arrival::land() { phase_ = Phase::Landed; }

Vec3 Arrival::seat() const { return jump_ - ahead_ * (kFlight * (kAboard - std::min(phase_time_, kAboard))); }

Vec3 Arrival::velocity(Vec3 steering, bool faster) const {
    if (phase_ == Phase::Falling) return drift_ + Vec3{0, -kGravity * phase_time_, 0};
    // The parachute slows the fall little by little.
    const float opening = kGravity * kFall + (kSinking - kGravity * kFall) * canopy_;
    return drift_ + steering + Vec3{0, -(faster ? kSinkingFast : opening), 0};
}

Vec3 Arrival::helicopter() const {
    const float after = helicopter_time_ - kAboard;  // since the jump, negative before
    const float gone = std::max(after, 0.0f);
    const Vec3 right{-ahead_.z, 0, ahead_.x};
    return jump_ + right * kCabin.x + Vec3{0, kCabin.y + 0.5f * gone * gone, 0} +
           ahead_ * (kFlight * after + kLeaving * gone * gone / 2);
}

void Arrival::sync(Archive& data) {
    data.sync_choice(phase_, static_cast<Phase>(static_cast<int>(Phase::Landed) + 1));
    bool seen = flying() || helicopter_here() || canopy_ > 0;
    data.sync(seen);
    if (!seen) {
        helicopter_time_ = kHelicopterStays;
        canopy_ = 0;
        return;
    }
    for (Vec3* value : {&jump_, &ahead_, &drift_}) data.sync(*value);
    for (float* value : {&yaw_, &phase_time_, &helicopter_time_, &canopy_}) data.sync(*value);
}

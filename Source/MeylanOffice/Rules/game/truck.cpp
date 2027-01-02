#include "game/truck.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>

#include "game/archive.h"

namespace {

constexpr float kCornerRadius = 6.0f;
constexpr int kCornerSteps = 12;
constexpr float kAxle = 1.8f;  // from the middle to the wheels
constexpr float kFastest = 18.0f;
constexpr float kBraking = 3.5f;
constexpr float kFastestBack = 18.0f;
constexpr float kStarting = 4.0f;
constexpr float kDoorTime = 0.6f;
constexpr float kBehind = 0.8f;  // from the doors to the feet of the ones who get out

float length(Vec3 v) { return std::sqrt(dot(v, v)); }

}  // namespace

Truck::Truck(const std::vector<Vec3>& corners) {
    if (corners.size() < 2) throw std::runtime_error("the truck needs a path of at least two points");
    way_.push_back(corners.front());
    for (std::size_t i = 1; i + 1 < corners.size(); ++i) {
        const Vec3 in = corners[i] - corners[i - 1], out = corners[i + 1] - corners[i];
        const float radius = std::min({kCornerRadius, length(in) / 2, length(out) / 2});
        const Vec3 from = corners[i] - normalize(in) * radius, to = corners[i] + normalize(out) * radius;
        for (int step = 0; step <= kCornerSteps; ++step) {
            const float t = static_cast<float>(step) / kCornerSteps;
            way_.push_back(from * ((1 - t) * (1 - t)) + corners[i] * (2 * t * (1 - t)) + to * (t * t));
        }
    }
    way_.push_back(corners.back());
    lengths_.push_back(0);
    for (std::size_t i = 1; i < way_.size(); ++i) lengths_.push_back(lengths_.back() + length(way_[i] - way_[i - 1]));

    const Vec3 last = corners.back() - corners[corners.size() - 2];
    if (std::min(std::abs(last.x), std::abs(last.z)) > 0.01f) throw std::runtime_error("the truck must park along an axis");
}

void Truck::come() {
    state_ = State::Arriving;
    distance_ = 0;
    doors_ = 0;
}

void Truck::park() {
    state_ = State::Parked;
    distance_ = lengths_.back();
    speed_ = 0;
    doors_ = 1;
}

void Truck::leave() {
    if (state_ != State::Away) state_ = State::Leaving;
}

void Truck::update(float dt) {
    const float opening = state_ == State::Parked ? dt / kDoorTime : -dt / kDoorTime;
    doors_ = std::clamp(doors_ + opening, 0.0f, 1.0f);
    if (state_ == State::Arriving) {
        const float left = lengths_.back() - distance_;
        speed_ = std::min(kFastest, std::sqrt(2 * kBraking * left) + 0.2f);
        distance_ += speed_ * dt;
        if (distance_ < lengths_.back()) return;
        distance_ = lengths_.back();
        speed_ = 0;
        state_ = State::Parked;
    } else if (state_ == State::Leaving && doors_ == 0) {
        speed_ = std::min(kFastestBack, speed_ + kStarting * dt);
        distance_ -= speed_ * dt;
        if (distance_ > 0) return;
        distance_ = speed_ = 0;
        state_ = State::Away;
    }
}

Vec3 Truck::at(float distance) const {
    // Straight on before the first point and after the last one.
    auto next = std::upper_bound(lengths_.begin() + 1, lengths_.end() - 1, distance);
    const auto i = static_cast<std::size_t>(std::distance(lengths_.begin(), next));
    const float part = (distance - lengths_[i - 1]) / std::max(lengths_[i] - lengths_[i - 1], 0.001f);
    return way_[i - 1] + (way_[i] - way_[i - 1]) * part;
}

Vec3 Truck::place() const { return (at(distance_ - kAxle) + at(distance_ + kAxle)) * 0.5f; }

float Truck::yaw() const {
    const Vec3 ahead = at(distance_ + kAxle) - at(distance_ - kAxle);
    return std::atan2(ahead.x, -ahead.z);
}

Vec3 Truck::way_in() const {
    const Vec3 ahead = normalize(way_.back() - way_[way_.size() - 2]);
    return way_.back() - ahead * (kSize.z / 2 + kBehind);
}

Box Truck::parked() const {
    const Vec3 ahead = way_.back() - way_[way_.size() - 2];
    const bool along_x = std::abs(ahead.x) > std::abs(ahead.z);
    const Vec3 half{(along_x ? kSize.z : kSize.x) / 2, 0, (along_x ? kSize.x : kSize.z) / 2};
    return {way_.back() - half, way_.back() + half + Vec3{0, kSize.y, 0}, {}};
}

Vec3 Truck::from_truck(Vec3 way) const {
    const float c = std::cos(yaw()), s = std::sin(yaw());
    return {way.x * c + way.z * s, way.y, way.z * c - way.x * s};
}

Vec3 Truck::push_out(Vec3 feet, float radius) const {
    if (state_ == State::Away) return feet;
    const Vec3 at = from_truck(feet - place());
    const float side = kSize.x / 2 + radius - std::abs(at.x), end = kSize.z / 2 + radius - std::abs(at.z);
    if (side <= 0 || end <= 0 || at.y >= kSize.y) return feet;
    const float c = std::cos(yaw()), s = std::sin(yaw());
    if (side < end) return feet + Vec3{c, 0, s} * std::copysign(side, at.x);
    return feet + Vec3{-s, 0, c} * std::copysign(end, at.z);
}

std::optional<float> Truck::hit_by_ray(Vec3 origin, Vec3 direction) const {
    if (state_ == State::Away) return std::nullopt;
    const Vec3 half{kSize.x / 2, 0, kSize.z / 2};
    return Box{half * -1, half + Vec3{0, kSize.y, 0}, {}}.hit_by_ray(from_truck(origin - place()), from_truck(direction));
}

void Truck::sync(Archive& data) {
    data.sync_choice(state_, static_cast<State>(static_cast<int>(State::Leaving) + 1));
    data.sync(distance_);
    data.sync(speed_);
    data.sync_part(doors_);
}

#include "game/player.h"

#include <algorithm>
#include <cmath>

#include "game/archive.h"

namespace {

constexpr float kRadius = 0.3f;  // a player is a box, 0.6 m wide
constexpr float kHeight = 1.8f;
constexpr float kWalkSpeed = 4.0f;
constexpr float kRunSpeed = 7.0f;
constexpr float kJumpSpeed = 4.5f;
constexpr float kGravity = 12.0f;
constexpr float kMaxPitch = 1.5f;
constexpr float kStepHeight = 0.25f;     // climbed without jumping
constexpr float kClimbSmoothing = 12.0f;  // how fast the eyes follow, per second
constexpr float kGap = 0.001f;  // kept between a player and a wall, against rounding errors
constexpr float kLookingDown = -0.45f;  // from the helicopter
constexpr float kNews = 5.0f;
constexpr float kFallTime = 0.7f;     // seconds, once they are down
constexpr float kEyesDown = 0.35f;
constexpr float kSteering = 3.0f;  // under the parachute
constexpr float kShakeTime = 0.6f;  // seconds
constexpr float kShake = 0.035f;    // radians

}  // namespace

Player::Player(Vec3 start, float yaw, float drop) : arrival_(drop > 0 ? Arrival(start, yaw, drop) : Arrival()), feet_(start), yaw_(yaw) {
    if (!arrival_.flying()) return;
    feet_ = arrival_.seat();
    pitch_ = kLookingDown;
}

Camera Player::camera() const {
    return {feet_ + Vec3{0, kEyes + (kEyesDown - kEyes) * fallen_ * fallen_ - climbing_, 0},
            yaw_ + kShake * shaken_ * shaken_ * std::sin(elapsed_ * 61), std::clamp(pitch_ + kShake * shaken_ * shaken_ * std::sin(elapsed_ * 47), -kMaxPitch, kMaxPitch)};
}

Box Player::body() const { return {feet_ - Vec3{kRadius, 0, kRadius}, feet_ + Vec3{kRadius, kHeight, kRadius}, {}}; }

Controls Player::able(const Controls& asked, float dt) {
    if (!down()) return asked;
    fallen_ = std::min(1.0f, fallen_ + dt / kFallTime);
    Controls controls;
    controls.turn = asked.turn;
    controls.look_up = asked.look_up;
    return controls;
}

void Player::update(const Controls& controls, const Room& room, float elapsed, float dt) {
    elapsed_ = elapsed;
    health_.update(dt);
    yaw_ += controls.turn;
    const float pitch_before = pitch_;
    pitch_ = std::clamp(pitch_ + controls.look_up, -kMaxPitch, kMaxPitch);
    if (held_) return;

    const Vec3 right = Camera{{}, yaw_, 0}.right();
    const Vec3 ahead = Camera{{}, yaw_, 0}.forward();
    Vec3 walk = right * controls.strafe + ahead * controls.advance;
    const float length = std::sqrt(dot(walk, walk));
    if (length > 1) walk = walk * (1 / length);  // not faster in diagonal
    const Vec3 before = feet_;
    const bool flying = arrival_.flying();
    if (flying) {
        fly(walk * kSteering, controls.run, room, dt);
        walk = {};
    } else {
        arrival_.update(dt);
        fall_speed_ -= kGravity * dt;
    }
    walk = walk * ((controls.run ? kRunSpeed : kWalkSpeed) * dt);
    if (controls.jump && on_ground_) fall_speed_ = kJumpSpeed - kGravity * dt;
    climbing_ *= std::exp(-kClimbSmoothing * dt);

    // One axis at a time: the player slides along the walls instead of sticking to them.
    if (!flying) {
        move(0, walk.x, room);
        move(2, walk.z, room);
        on_ground_ = false;
        move(1, fall_speed_ * dt, room);
    }
    stay_around(room);

    const float moved = std::hypot(feet_.x - before.x, feet_.z - before.z);
    speed_ = dt > 0 ? (feet_ - before) * (1 / dt) : Vec3{};
    news_ = std::max(0.0f, news_ - dt);
    weapon_.update(controls.turn, pitch_ - pitch_before, on_ground_ && dt > 0 ? moved / dt : 0, dt);
}

void Player::rise(Vec3 feet, float health) {
    health_.rise(health);
    feet_ = feet;
    fallen_ = fall_speed_ = 0;
    held_ = false;
}

void Player::hold(Vec3 feet) {
    feet_ = feet;
    fall_speed_ = 0;
    speed_ = {};
    held_ = true;
}

void Player::wait_aloft(Vec3 feet, float yaw) {
    if (!aloft_) pitch_ = kLookingDown;
    hold(feet);
    yaw_ = yaw;
    fallen_ = 0;
    aloft_ = true;
}

void Player::recover(float dt) { shaken_ = std::max(0.0f, shaken_ - dt / kShakeTime); }

void Player::shake(float amount) { shaken_ = std::max(shaken_, std::clamp(amount, 0.0f, 1.0f)); }

void Player::find_axe() {
    arsenal_.find(WeaponKind::Axe);
    news_ = kNews;
}

void Player::start_with_pistol() {
    arsenal_ = Arsenal::only_pistol();
    grenades_ = Grenades(0);
}

void Player::fly(Vec3 steering, bool faster, const Room& room, float dt) {
    arrival_.update(dt);
    if (arrival_.phase() == Arrival::Phase::Aboard) {
        feet_ = arrival_.seat();
        return;
    }
    const Vec3 speed = arrival_.velocity(steering, faster);
    move(0, speed.x * dt, room);
    move(2, speed.z * dt, room);
    move(1, speed.y * dt, room);
    if (!on_ground_) return;
    arrival_.land();
    fall_speed_ = 0;
}

void Player::stay_around(const Room& room) {
    if (arrival_.phase() == Arrival::Phase::Aboard) return;
    if (room.truck) {
        const Vec3 out = room.truck->push_out(feet_, kRadius);
        if (fits(out, room.solids)) feet_ = out;
    }
    if (!room.around) return;
    feet_.x = std::clamp(feet_.x, room.around->min.x, room.around->max.x);
    feet_.z = std::clamp(feet_.z, room.around->min.z, room.around->max.z);
}

void Player::move(int axis, float distance, const Room& room) {
    feet_[axis] += distance;
    const Vec3 below{kRadius, 0, kRadius};
    const Vec3 above{kRadius, kHeight, kRadius};
    for (const Box& box : room.solids) {
        if (!box.overlaps(feet_ - below, feet_ + above)) continue;
        if (axis != 1 && climb(box, room)) continue;
        if (distance > 0)
            feet_[axis] = box.min[axis] - above[axis] - kGap;
        else
            feet_[axis] = box.max[axis] + below[axis] + kGap;
        if (axis == 1) {
            on_ground_ = distance < 0;
            fall_speed_ = 0;
        }
    }
}

bool Player::fits(Vec3 feet, const std::vector<Box>& solids) {
    const Vec3 min = feet - Vec3{kRadius, 0, kRadius};
    const Vec3 max = feet + Vec3{kRadius, kHeight, kRadius};
    return std::none_of(solids.begin(), solids.end(), [&](const Box& box) { return box.overlaps(min, max); });
}

bool Player::climb(const Box& box, const Room& room) {
    const float height = box.max.y + kGap - feet_.y;
    if (!on_ground_ || height > kStepHeight) return false;
    const Vec3 above = feet_ + Vec3{0, height, 0};
    if (!fits(above, room.solids)) return false;
    feet_ = above;
    climbing_ += height;
    return true;
}

void Player::sync(Archive& data) {
    data.sync(gone_);
    if (gone_) return;
    arrival_.sync(data);
    health_.sync(data);
    arsenal_.sync(data);
    grenades_.sync(data);
    data.sync(feet_);
    data.sync(speed_);
    for (float* value : {&yaw_, &pitch_, &fall_speed_, &fallen_, &shaken_, &news_, &climbing_}) data.sync(*value);
    data.sync(shots_);
    data.sync(on_ground_);
    data.sync(held_);
    data.sync(aloft_);
}

void Player::put(Vec3 feet, float yaw) {
    feet_ = feet;
    yaw_ = yaw;
}

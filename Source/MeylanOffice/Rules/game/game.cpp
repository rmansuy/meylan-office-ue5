#include "game/game.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace {

constexpr float kRadius = 0.3f;  // the player is a box, 0.6 m wide
constexpr float kHeight = 1.8f;
constexpr float kEyes = 1.65f;
constexpr float kWalkSpeed = 4.0f;
constexpr float kRunSpeed = 7.0f;
constexpr float kJumpSpeed = 4.5f;
constexpr float kGravity = 12.0f;
constexpr float kMaxPitch = 1.5f;
constexpr float kStepHeight = 0.25f;     // climbed without jumping
constexpr float kClimbSmoothing = 12.0f;  // how fast the eyes follow, per second
constexpr float kGap = 0.001f;  // kept between the player and a wall, against rounding errors
constexpr std::size_t kMaxImpacts = 200;
constexpr Vec3 kBits{0.25f, 1.00f, 0.35f};  // what the hackers are made of
constexpr float kLookingDown = -0.45f;  // from the helicopter
constexpr float kSteering = 3.0f;  // under the parachute
constexpr float kBeyond = 10.0f;   // how far from where the others walk the player may go

}  // namespace

Game::Game(Level level, std::uint32_t seed) : level_(std::move(level)), solids_(level_.solids()) {
    for (const Box& area : level_.walk_areas) {
        if (!around_) around_ = area;
        for (int axis = 0; axis < 3; ++axis) {
            around_->min[axis] = std::min(around_->min[axis], area.min[axis] - kBeyond);
            around_->max[axis] = std::max(around_->max[axis], area.max[axis] + kBeyond);
        }
    }
    if (level_.lolo) mission_.emplace(level_, seed);
    restart();
}

bool Game::won() const { return mission_ && mission_->state() == Mission::State::Won; }

bool Game::lost() const { return mission_ && mission_->state() == Mission::State::Lost; }

void Game::restart() {
    if (mission_) mission_->restart();
    impacts_.clear();
    hits_.clear();
    if (!broken_.empty()) solids_ = level_.solids();
    broken_.clear();
    feet_ = level_.player_start;
    arrival_ = level_.player_drop > 0 ? Arrival(feet_, level_.player_yaw, level_.player_drop) : Arrival();
    if (arrival_.flying()) feet_ = arrival_.seat();
    yaw_ = level_.player_yaw;
    pitch_ = arrival_.flying() ? kLookingDown : 0;
    fall_speed_ = 0;
    arsenal_ = {};
    shots_ = 0;
    weapon_ = {};
    climbing_ = 0;
    elapsed_ = 0;
    on_ground_ = false;
}

Camera Game::camera() const { return {feet_ + Vec3{0, kEyes - climbing_, 0}, yaw_, pitch_}; }

void Game::update(const Controls& controls, float dt) {
    hits_.clear();
    if (controls.restart) {
        restart();
        return;
    }
    // After a long pause (window dragged...), a big step would go through the walls.
    dt = std::min(dt, 1.0f / 30);
    if (!won() && !lost()) elapsed_ += dt;
    if (mission_) mission_->update(dt);

    yaw_ += controls.turn;
    const float pitch_before = pitch_;
    pitch_ = std::clamp(pitch_ + controls.look_up, -kMaxPitch, kMaxPitch);

    const Vec3 right = Camera{{}, yaw_, 0}.right();
    const Vec3 ahead = Camera{{}, yaw_, 0}.forward();
    Vec3 walk = right * controls.strafe + ahead * controls.advance;
    const float length = std::sqrt(dot(walk, walk));
    if (length > 1) walk = walk * (1 / length);  // not faster in diagonal
    const Vec3 before = feet_;
    const bool flying = arrival_.flying();
    if (flying) {
        fly(walk * kSteering, controls.run, dt);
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
        move(0, walk.x);
        move(2, walk.z);
        on_ground_ = false;
        move(1, fall_speed_ * dt);
    }
    stay_around();

    const float moved = std::hypot(feet_.x - before.x, feet_.z - before.z);
    weapon_.update(controls.turn, pitch_ - pitch_before, on_ground_ && dt > 0 ? moved / dt : 0, dt);

    if (arsenal_.update({controls.shoot, controls.reload, controls.take, controls.next_weapon}, dt)) shoot();
}

void Game::fly(Vec3 steering, bool faster, float dt) {
    arrival_.update(dt);
    if (arrival_.phase() == Arrival::Phase::Aboard) {
        feet_ = arrival_.seat();
        return;
    }
    const Vec3 speed = arrival_.velocity(steering, faster);
    move(0, speed.x * dt);
    move(2, speed.z * dt);
    move(1, speed.y * dt);
    if (!on_ground_) return;
    arrival_.land();
    fall_speed_ = 0;
}

void Game::stay_around() {
    if (arrival_.phase() == Arrival::Phase::Aboard) return;
    if (mission_) {
        const Vec3 out = mission_->truck().push_out(feet_, kRadius);
        if (is_free(out)) feet_ = out;
    }
    if (!around_) return;
    feet_.x = std::clamp(feet_.x, around_->min.x, around_->max.x);
    feet_.z = std::clamp(feet_.z, around_->min.z, around_->max.z);
}

void Game::move(int axis, float distance) {
    feet_[axis] += distance;
    const Vec3 below{kRadius, 0, kRadius};
    const Vec3 above{kRadius, kHeight, kRadius};
    for (const Box& box : solids_) {
        if (!box.overlaps(feet_ - below, feet_ + above)) continue;
        if (axis != 1 && climb(box)) continue;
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

bool Game::is_free(Vec3 feet) const {
    const Vec3 min = feet - Vec3{kRadius, 0, kRadius};
    const Vec3 max = feet + Vec3{kRadius, kHeight, kRadius};
    return std::none_of(solids_.begin(), solids_.end(),
                        [&](const Box& box) { return box.overlaps(min, max); });
}

bool Game::climb(const Box& box) {
    const float height = box.max.y + kGap - feet_.y;
    if (!on_ground_ || height > kStepHeight) return false;
    const Vec3 above = feet_ + Vec3{0, height, 0};
    if (!is_free(above)) return false;
    feet_ = above;
    climbing_ += height;
    return true;
}

void Game::shoot() {
    ++shots_;
    const Camera eyes = camera();
    const WeaponSpec& weapon = arsenal_.spec();
    const Vec3 ahead = eyes.forward(), right = eyes.right(), up = eyes.up();
    for (int i = 0; i < weapon.pellets; ++i) {
        const float far = weapon.spread * std::sqrt(dice_.between(0, 1)), turn = dice_.between(0, 2 * std::numbers::pi_v<float>);
        shoot(eyes.position, normalize(ahead + right * (far * std::cos(turn)) + up * (far * std::sin(turn))), weapon.damage);
    }
}

void Game::shoot(Vec3 from, Vec3 direction, const Damage& damage) {
    while (true) {
        std::size_t what = solids_.size();
        float nearest = std::numeric_limits<float>::infinity();
        for (std::size_t i = 0; i < solids_.size(); ++i)
            if (auto distance = solids_[i].hit_by_ray(from, direction); distance && *distance < nearest) {
                nearest = *distance;
                what = i;
            }
        bool truck = false;
        if (mission_)
            if (auto distance = mission_->truck().hit_by_ray(from, direction); distance && *distance < nearest) {
                nearest = *distance;
                truck = true;
            }
        if (mission_)
            if (auto distance = mission_->shoot(from, direction, nearest, damage)) {
                hits_.push_back({from + direction * *distance, direction * -1.0f, direction, HitKind::Hacker, kBits});
                return;
            }
        if (nearest == std::numeric_limits<float>::infinity()) return;
        const Vec3 place = from + direction * nearest;
        if (truck) {  // no mark: it leaves
            hits_.push_back({place, direction * -1.0f, direction, HitKind::Metal, {}});
            return;
        }
        const Box box = solids_[what];
        hits_.push_back(Hit::on(box, place, direction));
        if (!box.glass) {
            if (impacts_.size() == kMaxImpacts) impacts_.erase(impacts_.begin());
            impacts_.push_back(hits_.back());
            return;
        }
        // The window breaks, and the bullet goes on.
        broken_.push_back(box);
        solids_.erase(solids_.begin() + static_cast<std::ptrdiff_t>(what));
    }
}

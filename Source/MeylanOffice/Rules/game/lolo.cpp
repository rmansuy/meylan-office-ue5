#include "game/lolo.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "game/archive.h"

namespace {

constexpr float kWalk = 2.4f;    // metres per second
constexpr float kFlee = 3.3f;    // rested
constexpr float kTired = 1.9f;   // out of breath
constexpr float kBreath = 9.0f;  // seconds of running
constexpr float kRecovery = 14.0f;
constexpr float kDanger = 9.0f;  // metres to walk: a hacker is close
constexpr float kThinking = 0.5f;
constexpr float kStay = 3.0f;    // metres: Lolo does not change plans for less
constexpr float kTaste = 20.0f;  // metres: a place can please that much more than another
constexpr float kShortStay = 7.0f, kLongStay = 18.0f;  // seconds in a hiding place, then Lolo looks for a better one
constexpr float kDetour = 9.0f;  // metres

constexpr float kFist = 1.2f;    // metres
constexpr int kPunch = 8;        // out of 100
constexpr float kStun = 0.5f;
constexpr float kBetweenPunches = 1.1f;

constexpr float kLongArm = 1.4f; // with the axe
constexpr int kChop = 35;
constexpr float kChopStun = 0.4f;
constexpr float kBetweenChops = 2.2f;
constexpr float kWorthIt = 8.0f; // metres to walk for the axe

constexpr float kChest = 1.0f, kChestHidden = 0.55f;

}  // namespace

Lolo::Lolo(const NavGrid& grid, int home, float yaw) : body_(grid, home, yaw), home_yaw_(yaw) {}

Vec3 Lolo::chest() const { return body_.feet() + Vec3{0, hidden_ ? kChestHidden : kChest, 0}; }

void Lolo::be_carried(const Character& kidnapper) {
    body_ = kidnapper;
    hidden_ = false;
    thinking_ = 0;
    route_.go_straight();
    punch_ = 0;
}

void Lolo::be_played(Vec3 feet, float yaw, int point, bool down) {
    body_.put(feet, yaw);
    if (point >= 0) body_.stand_near(point);
    hidden_ = down;  // on their knees
}

void Lolo::update(const NavGrid& grid, const std::vector<Place>& places, const std::vector<Place>& corners,
                  const NavGrid::Field& to_lolo, std::vector<Hacker>& hackers, Dice& dice, float dt, const Place* axe) {
    fight(hackers, dt);

    float closest = std::numeric_limits<float>::infinity();
    bool hunted = false;
    Vec3 threat;
    for (const Hacker& hacker : hackers) {
        if (!hacker.alive()) continue;
        hunted = true;
        const float way = to_lolo[static_cast<std::size_t>(hacker.body.point())];
        if (way >= closest) continue;
        closest = way;
        threat = hacker.body.feet();
    }
    thinking_ -= dt;
    const bool fleeing = closest < kDanger;
    if (axe && !has_axe_ && hunted && !fleeing && axe->distances[static_cast<std::size_t>(body_.point())] < kWorthIt) {
        hidden_ = false;
        route_.go_straight();
        has_axe_ = body_.walk(grid, axe->distances, kWalk * dt);
        return;
    }
    if (fleeing) route_.go_straight();
    if (hidden_) patience_ -= dt;
    if (!hunted) {
        if (going_to_ != 0) route_.go_straight();
        going_to_ = 0;
        thinking_ = 0;
    } else if (thinking_ <= 0 && places.size() > 1) {
        const bool bored = hidden_ && patience_ <= 0 && !fleeing;
        if (going_to_ == 0 || bored || tastes_.size() != places.size()) {
            tastes_.resize(places.size());
            for (float& taste : tastes_) taste = dice.between(0, kTaste);
        }
        if (going_to_ == 0 || fleeing || bored) {
            const std::size_t next = safest(places, hackers, bored);
            if (next != going_to_) hide_in(next, places, corners, fleeing, dice);
            thinking_ = kThinking;
        }
    }

    const float speed = fleeing ? kTired + (kFlee - kTired) * breath_ : kWalk;
    bool there = body_.walk(grid, route_.way(places[going_to_].distances), speed * dt);
    if (there && route_.turns_aside()) {
        route_.go_straight();
        there = false;
    }
    breath_ = std::clamp(breath_ + (fleeing && !there ? -dt / kBreath : dt / kRecovery), 0.0f, 1.0f);
    hidden_ = there && going_to_ != 0 && punch_ == 0;
    if (there && going_to_ == 0)
        body_.look_to(home_yaw_);
    else if (there && hunted)
        body_.look_at(threat);
}

void Lolo::fight(std::vector<Hacker>& hackers, float dt) {
    lower_fist(dt);
    rest_ -= dt;
    if (rest_ > 0) return;
    Hacker* closest = nullptr;
    float away = has_axe_ ? kLongArm : kFist;
    for (Hacker& hacker : hackers) {
        const Vec3 way = hacker.body.feet() - body_.feet();
        const float distance = std::sqrt(dot(way, way));
        if (!hacker.alive() || distance > away) continue;
        away = distance;
        closest = &hacker;
    }
    if (!closest) return;
    body_.look_at(closest->body.feet());
    closest->health = std::max(0, closest->health - (has_axe_ ? kChop : kPunch));
    closest->hurt = 1;
    closest->stunned = std::max(closest->stunned, (has_axe_ ? kChopStun : kStun) * closest->spec().stun);
    punch_ = 1;
    ++punches_;
    rest_ = has_axe_ ? kBetweenChops : kBetweenPunches;
}

void Lolo::hide_in(std::size_t place, const std::vector<Place>& places, const std::vector<Place>& corners, bool hurry, Dice& dice) {
    going_to_ = place;
    patience_ = dice.between(kShortStay, kLongStay);
    route_.go_straight();
    if (!hurry && dice.chance(0.6f)) route_.choose(corners, places[place].distances, body_.point(), kDetour, dice);
}

// move: anywhere but here.
std::size_t Lolo::safest(const std::vector<Place>& places, const std::vector<Hacker>& hackers, bool move) const {
    std::size_t best = going_to_;
    float best_score = -std::numeric_limits<float>::infinity();
    const auto here = static_cast<std::size_t>(body_.point());
    for (std::size_t i = 1; i < places.size(); ++i) {
        if (move && i == going_to_) continue;
        const float way = places[i].distances[here];
        float closest = std::numeric_limits<float>::infinity();
        for (const Hacker& hacker : hackers)
            if (hacker.alive()) closest = std::min(closest, places[i].distances[static_cast<std::size_t>(hacker.body.point())]);
        // Far from the hackers, and Lolo must get there before them.
        const float score = std::min(closest - way, 15.0f) - 0.3f * way + tastes_[i] + (i == going_to_ ? kStay : 0);
        if (score <= best_score) continue;
        best_score = score;
        best = i;
    }
    return best;
}

void Lolo::lower_fist(float dt) { punch_ = std::max(0.0f, punch_ - 4 * dt); }

void Lolo::sync(Archive& data) {
    body_.sync(data);
    data.sync_short(punches_);
    data.sync(hidden_);
    data.sync(has_axe_);
}

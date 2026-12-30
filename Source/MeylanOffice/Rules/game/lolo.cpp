#include "game/lolo.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

constexpr float kWalk = 2.4f;    // metres per second
constexpr float kFlee = 3.3f;    // rested
constexpr float kTired = 1.9f;   // out of breath
constexpr float kBreath = 9.0f;  // seconds of running
constexpr float kRecovery = 14.0f;
constexpr float kDanger = 9.0f;  // metres to walk: a hacker is close
constexpr float kThinking = 0.5f;
constexpr float kStay = 3.0f;    // metres: Lolo does not change plans for less

constexpr float kFist = 1.2f;    // metres
constexpr int kPunch = 8;        // out of 100
constexpr float kStun = 0.5f;
constexpr float kBetweenPunches = 1.1f;

constexpr float kChest = 1.0f, kChestHidden = 0.55f;

}  // namespace

Lolo::Lolo(const NavGrid& grid, int home, float yaw) : body_(grid, home, yaw), home_yaw_(yaw) {}

Vec3 Lolo::chest() const { return body_.feet() + Vec3{0, hidden_ ? kChestHidden : kChest, 0}; }

void Lolo::be_carried(const Character& kidnapper) {
    body_ = kidnapper;
    hidden_ = false;
    thinking_ = 0;
    punch_ = 0;
}

void Lolo::update(const NavGrid& grid, const std::vector<Place>& places, const NavGrid::Field& to_lolo,
                  std::vector<Hacker>& hackers, float dt) {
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
    if (!hunted) {
        going_to_ = 0;
        thinking_ = 0;
    } else if (thinking_ <= 0 && places.size() > 1 && (going_to_ == 0 || closest < kDanger)) {
        going_to_ = safest(places, hackers);
        thinking_ = kThinking;
    }

    const bool fleeing = closest < kDanger;
    const float speed = fleeing ? kTired + (kFlee - kTired) * breath_ : kWalk;
    const bool there = body_.walk(grid, places[going_to_].distances, speed * dt);
    breath_ = std::clamp(breath_ + (fleeing && !there ? -dt / kBreath : dt / kRecovery), 0.0f, 1.0f);
    hidden_ = there && going_to_ != 0 && punch_ == 0;
    if (there && going_to_ == 0)
        body_.look_to(home_yaw_);
    else if (there && hunted)
        body_.look_at(threat);
}

void Lolo::fight(std::vector<Hacker>& hackers, float dt) {
    punch_ = std::max(0.0f, punch_ - 4 * dt);
    rest_ -= dt;
    if (rest_ > 0) return;
    Hacker* closest = nullptr;
    float away = kFist;
    for (Hacker& hacker : hackers) {
        const Vec3 way = hacker.body.feet() - body_.feet();
        const float distance = std::sqrt(dot(way, way));
        if (!hacker.alive() || distance > away) continue;
        away = distance;
        closest = &hacker;
    }
    if (!closest) return;
    body_.look_at(closest->body.feet());
    closest->health = std::max(0, closest->health - kPunch);
    closest->hurt = 1;
    closest->stunned = kStun;
    punch_ = 1;
    ++punches_;
    rest_ = kBetweenPunches;
}

std::size_t Lolo::safest(const std::vector<Place>& places, const std::vector<Hacker>& hackers) const {
    std::size_t best = going_to_;
    float best_score = -std::numeric_limits<float>::infinity();
    const auto here = static_cast<std::size_t>(body_.point());
    for (std::size_t i = 1; i < places.size(); ++i) {
        const float way = places[i].distances[here];
        float closest = std::numeric_limits<float>::infinity();
        for (const Hacker& hacker : hackers)
            if (hacker.alive()) closest = std::min(closest, places[i].distances[static_cast<std::size_t>(hacker.body.point())]);
        // Far from the hackers, and Lolo must get there before them.
        const float score = std::min(closest - way, 15.0f) - 0.3f * way + (i == going_to_ ? kStay : 0);
        if (score <= best_score) continue;
        best_score = score;
        best = i;
    }
    return best;
}

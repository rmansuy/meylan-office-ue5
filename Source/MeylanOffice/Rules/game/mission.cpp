#include "game/mission.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace {

constexpr std::array kWaves{3, 5, 7, 9};  // hackers in each truck
constexpr float kBeforeFirstWave = 1.0f;
constexpr float kBetweenWaves = 3.0f;     // once the last truck is gone
constexpr float kBetweenHackers = 1.2f;

constexpr int kHealth = 100;
constexpr int kShotInBody = 50;  // one in the head is enough
constexpr float kHackerSpeed = 2.4f;
constexpr float kFasterPerWave = 0.2f;
constexpr float kCarryingSpeed = 1.7f;

constexpr float kReach = 0.9f;          // to hold Lolo
constexpr float kStruggle = 1.2f;       // seconds to hold Lolo before carrying them
constexpr float kEscort = 1.4f;         // the others keep this distance from the kidnapper
constexpr float kFieldLifetime = 0.4f;  // seconds between two searches of the way to Lolo
constexpr float kBodyLifetime = 4.0f;

constexpr float kSight = 25.0f;     // metres
constexpr float kHearing = 2.5f;    // Lolo is found even behind a desk
constexpr float kMemory = 3.0f;     // seconds after Lolo was last seen
constexpr float kLooking = 0.2f;    // seconds between two looks
constexpr float kEyes = 1.65f;

float length(Vec3 v) { return std::sqrt(dot(v, v)); }

}  // namespace

int Mission::waves() { return static_cast<int>(kWaves.size()); }

Mission::Mission(const Level& level) {
    if (!level.lolo || level.truck_path.empty()) throw std::runtime_error("the mission needs lolo and a truck_path");
    const Truck truck(level.truck_path);
    std::vector<Box> solids = level.solids();
    solids.push_back(truck.parked());  // to walk around it
    NavGrid grid(solids, *level.lolo, level.walk_areas);
    const int home = grid.nearest(*level.lolo);
    if (home < 0) throw std::runtime_error("lolo has no room to stand");
    if (grid.nearest(level.player_start) < 0) throw std::runtime_error("the player cannot walk to lolo");

    const auto place = [&](int point) { return Lolo::Place{point, grid.distances_to(point)}; };
    std::vector<Lolo::Place> places{place(home)};
    for (Vec3 hiding : level.hiding_places) {
        const int point = grid.nearest(hiding);
        if (point < 0) throw std::runtime_error("lolo cannot walk to a hiding_place");
        places.push_back(place(point));
    }
    if (places.size() > 32) throw std::runtime_error("the map has more than 31 hiding_place");
    const int doors = grid.nearest(truck.way_in());
    if (doors < 0) throw std::runtime_error("nobody can walk from the end of the truck_path to lolo");
    Lolo::Place to_truck = place(doors);

    std::erase_if(solids, [](const Box& box) { return box.glass; });
    ground_ = std::make_shared<const Ground>(Ground{std::move(solids), std::move(grid), home, level.lolo_yaw,
                                                    std::move(places), std::move(to_truck), truck});
    restart();
}

void Mission::restart() {
    state_ = State::Playing;
    lolo_ = Lolo(ground_->grid, ground_->home, ground_->home_yaw);
    truck_ = ground_->away;
    hackers_.clear();
    to_lolo_ = ground_->places[0].distances;
    to_lolo_point_ = ground_->home;
    to_lolo_age_ = known_ = look_ = 0;
    attacked_ = false;
    wave_ = to_send_ = sent_ = 0;
    wait_ = kBeforeFirstWave;
}

const Hacker* Mission::kidnapper() const {
    const auto found = std::find_if(hackers_.begin(), hackers_.end(), [](const Hacker& h) { return h.carries_lolo; });
    return found != hackers_.end() ? &*found : nullptr;
}

int Mission::hackers_left() const {
    return to_send_ + static_cast<int>(std::count_if(hackers_.begin(), hackers_.end(),
                                                     [](const Hacker& h) { return h.alive(); }));
}

void Mission::update(float dt) {
    truck_.update(dt);  // it also leaves after the end
    if (state_ != State::Playing) return;

    to_lolo_age_ += dt;
    if (lolo_.body().point() != to_lolo_point_ && to_lolo_age_ > kFieldLifetime) {
        to_lolo_point_ = lolo_.body().point();
        to_lolo_ = ground_->grid.distances_to(to_lolo_point_);
        to_lolo_age_ = 0;
    }

    send_hackers(dt);
    if (state_ != State::Playing) return;
    look_for_lolo(dt);
    attacked_ = false;
    for (Hacker& hacker : hackers_) {
        hacker.hurt = std::max(0.0f, hacker.hurt - 5 * dt);
        hacker.stunned = std::max(0.0f, hacker.stunned - dt);
        if (!hacker.alive())
            hacker.fallen += dt;
        else if (hacker.stunned == 0)
            move_hacker(hacker, dt);
        if (state_ != State::Playing) break;
    }
    if (state_ == State::Lost) {  // in the truck, which leaves
        std::erase_if(hackers_, [](const Hacker& h) { return h.carries_lolo; });
        truck_.leave();
        return;
    }
    std::erase_if(hackers_, [](const Hacker& h) { return h.fallen > kBodyLifetime; });

    if (!kidnapper()) lolo_.update(ground_->grid, ground_->places, to_lolo_, hackers_, dt);
}

void Mission::send_hackers(float dt) {
    if (to_send_ == 0 && hackers_left() > 0) return;  // the wave is fighting
    if (to_send_ == 0 && wave_ == waves()) {
        truck_.leave();
        state_ = State::Won;
        return;
    }
    if (to_send_ == 0) {
        if (truck_.state() == Truck::State::Parked) truck_.leave();  // empty
        if (truck_.state() != Truck::State::Away) return;
        wait_ -= dt;
        if (wait_ > 0) return;
        to_send_ = kWaves[static_cast<std::size_t>(wave_++)];
        truck_.come();
        return;
    }
    if (truck_.state() != Truck::State::Parked || truck_.doors() < 1) return;
    wait_ -= dt;
    if (wait_ > 0) return;

    Hacker hacker;
    hacker.body = Character(ground_->grid, ground_->truck.point);
    hacker.number = sent_;
    // Not all at the same speed, so that they do not walk in step.
    hacker.speed = kHackerSpeed + kFasterPerWave * static_cast<float>(wave_ - 1) + 0.15f * static_cast<float>(sent_ % 4);
    hacker.health = kHealth;
    hackers_.push_back(hacker);
    ++sent_;
    --to_send_;
    wait_ = to_send_ > 0 ? kBetweenHackers : kBetweenWaves;
}

// The hackers talk to each other: when one of them sees Lolo, they all know.
void Mission::look_for_lolo(float dt) {
    known_ = std::max(0.0f, known_ - dt);
    look_ -= dt;
    if (look_ > 0) return;
    look_ = kLooking;
    for (const Hacker& hacker : hackers_)
        if (hacker.alive() && sees_lolo(hacker)) {
            known_ = kMemory;
            return;
        }
}

bool Mission::sees_lolo(const Hacker& hacker) const {
    const Vec3 eyes = hacker.body.feet() + Vec3{0, kEyes, 0};
    const Vec3 way = lolo_.chest() - eyes;
    const float away = length(way);
    if (to_lolo_[static_cast<std::size_t>(hacker.body.point())] < kHearing) return true;
    if (away > kSight) return false;
    const Vec3 direction = way * (1 / away);
    return std::none_of(ground_->walls.begin(), ground_->walls.end(), [&](const Box& box) {
        const auto distance = box.hit_by_ray(eyes, direction);
        return distance && *distance < away;
    });
}

void Mission::move_hacker(Hacker& hacker, float dt) {
    const NavGrid& grid = ground_->grid;
    if (hacker.carries_lolo) {
        const bool inside = hacker.body.walk(grid, ground_->truck.distances, kCarryingSpeed * dt);
        lolo_.be_carried(hacker.body);
        if (inside) state_ = State::Lost;
        return;
    }
    const float away = length(hacker.body.feet() - lolo_.body().feet());
    if (kidnapper()) {
        if (away > kEscort) hacker.body.walk(grid, to_lolo_, hacker.speed * dt);
        return;
    }
    if (away > kReach) {
        hacker.grabbing = std::max(0.0f, hacker.grabbing - dt);
        if (known_ > 0)
            hacker.body.walk(grid, to_lolo_, hacker.speed * dt);
        else
            search(hacker, dt);
        return;
    }
    attacked_ = true;
    hacker.body.look_at(lolo_.body().feet());
    hacker.grabbing += dt;
    if (hacker.grabbing < kStruggle) return;
    hacker.carries_lolo = true;
    lolo_.be_carried(hacker.body);
}

// The desk first, where everybody knows Lolo works; then the hiding places, each hacker in another order.
void Mission::search(Hacker& hacker, float dt) {
    const auto& places = ground_->places;
    if (!hacker.body.walk(ground_->grid, places[hacker.searching].distances, hacker.speed * dt)) return;
    hacker.searched |= 1u << hacker.searching;
    if (hacker.searched == (places.size() == 32 ? ~0u : (1u << places.size()) - 1)) hacker.searched = 1u << hacker.searching;
    if (places.size() == 1) return;
    // The closest one, among those that nobody else looks into if there are any.
    float best = -1;
    std::size_t next = hacker.searching;
    for (std::size_t i = 0; i < places.size(); ++i) {
        if (hacker.searched & (1u << i)) continue;
        float cost = 1 + places[i].distances[static_cast<std::size_t>(hacker.body.point())];
        for (const Hacker& other : hackers_)
            if (&other != &hacker && other.alive() && other.searching == i) cost += 20;
        cost += static_cast<float>((static_cast<std::size_t>(hacker.number) * 7 + i * 3) % 5) * 2;
        if (best >= 0 && cost >= best) continue;
        best = cost;
        next = i;
    }
    hacker.searching = next;
}

std::optional<float> Mission::shoot(Vec3 origin, Vec3 direction, float max_distance) {
    if (state_ != State::Playing) return std::nullopt;
    Hacker* hit = nullptr;
    bool in_head = false;
    float nearest = max_distance;
    for (Hacker& hacker : hackers_) {
        if (!hacker.alive()) continue;
        const auto head = hacker.body.head_hit(origin, direction);
        const auto body = hacker.body.body_hit(origin, direction);
        if (head && *head < nearest) {
            nearest = *head;
            hit = &hacker;
            in_head = true;
        }
        if (body && *body < nearest) {
            nearest = *body;
            hit = &hacker;
            in_head = false;
        }
    }
    if (!hit) return std::nullopt;
    hit->hurt = 1;
    hit->health = in_head ? 0 : std::max(0, hit->health - kShotInBody);
    if (!hit->alive()) hit->carries_lolo = false;  // Lolo is where the kidnapper was
    return nearest;
}

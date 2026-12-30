#include "game/mission.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace {

struct Member {
    HackerKind kind;
    bool armed = false;
};
constexpr Member kOne{HackerKind::Regular}, kFast{HackerKind::Runner}, kBig{HackerKind::Brute};
constexpr Member kPistol{HackerKind::Regular, true}, kShotgun{HackerKind::Brute, true}, kBoss{HackerKind::Boss, true};

// Who is in each truck, in the order they get out.
const std::vector<Member> kWaves[] = {
    {kOne, kOne, kPistol},
    {kOne, kFast, kPistol, kFast, kPistol},
    {kFast, kPistol, kBig, kOne, kFast, kPistol, kShotgun},
    {kFast, kFast, kPistol, kShotgun, kOne, kFast, kBig, kPistol, kBoss},
};
constexpr float kBeforeFirstWave = 1.0f;
constexpr float kBetweenWaves = 3.0f;     // once the last truck is gone
constexpr float kBetweenHackers = 1.2f;

constexpr float kHackerSpeed = 2.4f;
constexpr float kFasterPerWave = 0.2f;

constexpr float kReach = 0.9f;          // to hold Lolo
constexpr float kDropped = 1.5f;        // seconds before moving again, after dropping Lolo
constexpr float kEscort = 1.4f;         // the others keep this distance from the kidnapper
constexpr float kFieldLifetime = 0.4f;  // seconds between two searches of the way to Lolo
constexpr float kBodyLifetime = 4.0f;

constexpr float kSight = 25.0f;     // metres
constexpr float kHearing = 2.5f;    // Lolo is found even behind a desk
constexpr float kMemory = 3.0f;     // seconds after Lolo was last seen
constexpr float kLooking = 0.2f;    // seconds between two looks
constexpr float kEyes = 1.65f;

constexpr float kFlashTime = 0.07f;  // seconds
constexpr float kGunHeight = 1.4f;   // above the feet
constexpr float kChest = 1.2f;       // of the player
constexpr float kFollowing = 4.0f;   // how fast their aim follows the player, per second

constexpr std::size_t kCorners = 24;
constexpr float kBetweenCorners = 4.0f;  // metres
constexpr float kDetour = 14.0f;    // metres, when they look for Lolo
constexpr float kFlank = 9.0f;      // when they know where Lolo is
constexpr float kNoMoreTurns = 5.0f;  // so close to Lolo, they go straight

float length(Vec3 v) { return std::sqrt(dot(v, v)); }

// Places all over the building, higher than the car park under it, far enough from each other. They do not change from one game to the next.
std::vector<Place> find_corners(const NavGrid& grid, const std::vector<Box>& roofs, float lowest) {
    std::vector<Place> corners;
    Dice dice;
    for (int i = 0; i < 2000 && corners.size() < kCorners; ++i) {
        const int point = static_cast<int>(dice.below(grid.size()));
        const Vec3 at = grid.position(point);
        const bool inside = at.y > lowest && std::any_of(roofs.begin(), roofs.end(), [&](const Box& box) {
            return box.min.y > at.y + 2 && box.min.x < at.x && box.max.x > at.x && box.min.z < at.z && box.max.z > at.z;
        });
        const bool alone = std::none_of(corners.begin(), corners.end(), [&](const Place& other) {
            return length(grid.position(other.point) - at) < kBetweenCorners;
        });
        if (inside && alone) corners.push_back({point, grid.distances_to(point)});
    }
    return corners;
}

}  // namespace

int Mission::waves() { return static_cast<int>(std::size(kWaves)); }

Mission::Mission(const Level& level, std::uint32_t seed) : dice_(seed) {
    if (!level.lolo || level.truck_path.empty()) throw std::runtime_error("the mission needs lolo and a truck_path");
    const Truck truck(level.truck_path);
    std::vector<Box> solids = level.solids();
    solids.push_back(truck.parked());  // to walk around it
    NavGrid grid(solids, *level.lolo, level.walk_areas);
    const int home = grid.nearest(*level.lolo);
    if (home < 0) throw std::runtime_error("lolo has no room to stand");
    if (grid.nearest(level.player_start) < 0) throw std::runtime_error("the player cannot walk to lolo");

    const auto place = [&](int point) { return Place{point, grid.distances_to(point)}; };
    std::vector<Place> places{place(home)};
    for (Vec3 hiding : level.hiding_places) {
        const int point = grid.nearest(hiding);
        if (point < 0) throw std::runtime_error("lolo cannot walk to a hiding_place");
        places.push_back(place(point));
    }
    if (places.size() > 32) throw std::runtime_error("the map has more than 31 hiding_place");
    const int doors = grid.nearest(truck.way_in());
    if (doors < 0) throw std::runtime_error("nobody can walk from the end of the truck_path to lolo");
    Place to_truck = place(doors);

    std::optional<Place> axe;
    if (level.lolo_axe) {
        const int point = grid.nearest(level.lolo_axe->base);
        if (point < 0) throw std::runtime_error("lolo cannot walk to the axe");
        axe = place(point);
    }

    std::vector<Place> corners = find_corners(grid, level.boxes, truck.way_in().y + 0.1f);
    std::erase_if(solids, [](const Box& box) { return box.glass; });
    ground_ = std::make_shared<const Ground>(Ground{std::move(solids), std::move(grid), home, level.lolo_yaw,
                                                    std::move(places), std::move(corners), std::move(to_truck), truck, std::move(axe)});
    restart();
}

void Mission::restart() {
    state_ = State::Playing;
    lolo_ = Lolo(ground_->grid, ground_->home, ground_->home_yaw);
    truck_ = ground_->away;
    hackers_.clear();
    gunshots_.clear();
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

const Hacker* Mission::boss() const {
    const auto found = std::find_if(hackers_.begin(), hackers_.end(), [](const Hacker& h) { return h.kind == HackerKind::Boss && h.alive(); });
    return found != hackers_.end() ? &*found : nullptr;
}

int Mission::hackers_left() const {
    return to_send_ + static_cast<int>(std::count_if(hackers_.begin(), hackers_.end(),
                                                     [](const Hacker& h) { return h.alive(); }));
}

void Mission::update(float dt, std::optional<Vec3> player) {
    gunshots_.clear();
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
        hacker.flash = std::max(0.0f, hacker.flash - dt / kFlashTime);
        hacker.stunned = std::max(0.0f, hacker.stunned - dt);
        if (!player) {
            hacker.aiming = 0;
            hacker.bullets = 0;
        }
        if (!hacker.alive())
            hacker.fallen += dt;
        else if (hacker.stunned == 0 && !(hacker.armed && player && aim_at(*player, hacker, dt)))
            move_hacker(hacker, dt);
        if (state_ != State::Playing) break;
    }
    if (state_ == State::Lost) {  // in the truck, which leaves
        std::erase_if(hackers_, [](const Hacker& h) { return h.carries_lolo; });
        truck_.leave();
        return;
    }
    std::erase_if(hackers_, [](const Hacker& h) { return h.fallen > kBodyLifetime; });

    if (!kidnapper()) lolo_.update(ground_->grid, ground_->places, ground_->corners, to_lolo_, hackers_, dice_, dt, ground_->axe ? &*ground_->axe : nullptr);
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
        to_send_ = static_cast<int>(kWaves[wave_++].size());
        truck_.come();
        return;
    }
    if (truck_.state() != Truck::State::Parked || truck_.doors() < 1) return;
    wait_ -= dt;
    if (wait_ > 0) return;

    const std::vector<Member>& wave = kWaves[wave_ - 1];
    Hacker hacker;
    const Member& member = wave[wave.size() - static_cast<std::size_t>(to_send_)];
    hacker.kind = member.kind;
    hacker.armed = member.armed;
    hacker.body = Character(ground_->grid, ground_->truck.point);
    hacker.number = sent_;
    // Not all at the same speed, so that they do not walk in step.
    hacker.speed = (kHackerSpeed + kFasterPerWave * static_cast<float>(wave_ - 1) + dice_.between(0, 0.45f)) * hacker.spec().speed * DifficultySpec::of(difficulty_).speed;
    hacker.health = hacker.spec().health;
    // Many look at the desk first: everybody knows that Lolo works there.
    look_into(hacker, dice_.chance(0.4f) ? 0 : dice_.below(ground_->places.size()));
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
            if (known_ == 0)
                for (Hacker& other : hackers_) close_in(other);
            known_ = kMemory;
            return;
        }
}

bool Mission::sees_lolo(const Hacker& hacker) const {
    return to_lolo_[static_cast<std::size_t>(hacker.body.point())] < kHearing || sees(hacker, lolo_.chest(), kSight);
}

bool Mission::sees(const Hacker& hacker, Vec3 place, float far) const {
    const Vec3 eyes = hacker.body.feet() + Vec3{0, kEyes * hacker.spec().size, 0};
    const Vec3 way = place - eyes;
    const float away = length(way);
    if (away > far) return false;
    const Vec3 direction = way * (1 / away);
    return std::none_of(ground_->walls.begin(), ground_->walls.end(), [&](const Box& box) {
        const auto distance = box.hit_by_ray(eyes, direction);
        return distance && *distance < away;
    });
}

// They stop to aim, which leaves the time to hide, shoot a few times, then go on for a while.
bool Mission::aim_at(Vec3 player, Hacker& hacker, float dt) {
    const bool holds_lolo = !kidnapper() && length(hacker.body.feet() - lolo_.body().feet()) <= kReach;
    if (hacker.carries_lolo || holds_lolo) {
        hacker.aiming = 0;
        hacker.bullets = 0;
        return false;
    }
    const HackerGun& gun = hacker.gun();
    const Vec3 chest = player + Vec3{0, kChest, 0};
    hacker.ready -= dt;
    hacker.glance -= dt;
    if (hacker.glance <= 0) {
        hacker.glance = kLooking;
        hacker.sees_player = sees(hacker, chest, gun.range);
    }
    if (hacker.bullets == 0 && (!hacker.sees_player || hacker.ready > 0)) {
        hacker.aiming = 0;
        return false;
    }
    hacker.target = hacker.shooting() ? hacker.target + (chest - hacker.target) * std::min(1.0f, kFollowing * dt) : chest;
    hacker.body.look_at(player);
    if (hacker.bullets == 0) {
        hacker.aiming += dt;
        if (hacker.aiming < gun.aiming * DifficultySpec::of(difficulty_).aiming) return true;
        hacker.bullets = gun.burst;
    }
    if (hacker.ready <= 0) pull_trigger(hacker);
    return true;
}

void Mission::pull_trigger(Hacker& hacker) {
    const HackerGun& gun = hacker.gun();
    const Vec3 from = hacker.body.feet() + Vec3{0, kGunHeight * hacker.spec().size, 0};
    const Vec3 ahead = normalize(hacker.target - from);
    const Vec3 right = normalize(cross(ahead, {0, 1, 0})), up = cross(right, ahead);
    for (int i = 0; i < gun.pellets; ++i) {
        const float far = gun.spread * std::sqrt(dice_.between(0, 1)), turn = dice_.between(0, 2 * std::numbers::pi_v<float>);
        gunshots_.push_back({from, normalize(ahead + right * (far * std::cos(turn)) + up * (far * std::sin(turn))), gun.damage, hacker.number, gun.weapon});
    }
    hacker.flash = 1;
    --hacker.bullets;
    hacker.aiming = 0;
    hacker.ready = hacker.bullets > 0 ? gun.between : dice_.between(gun.rest_low, gun.rest_high);
}

void Mission::move_hacker(Hacker& hacker, float dt) {
    const NavGrid& grid = ground_->grid;
    if (hacker.carries_lolo) {
        const bool inside = hacker.body.walk(grid, ground_->truck.distances, hacker.spec().carrying * dt);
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
        if (known_ > 0) {
            if (to_lolo_[static_cast<std::size_t>(hacker.body.point())] < kNoMoreTurns) hacker.route.go_straight();
            if (hacker.body.walk(grid, hacker.route.way(to_lolo_), hacker.speed * dt)) hacker.route.go_straight();
        } else
            search(hacker, dt);
        return;
    }
    attacked_ = true;
    hacker.body.look_at(lolo_.body().feet());
    hacker.grabbing += dt;
    if (hacker.grabbing < hacker.spec().struggle) return;
    hacker.carries_lolo = true;
    hacker.shaken = 0;
    lolo_.be_carried(hacker.body);
}

// Lolo has just been seen: some run straight there, the others come from another side.
void Mission::close_in(Hacker& hacker) {
    hacker.looking = 0;
    hacker.route.go_straight();
    if (dice_.chance(0.4f)) hacker.route.choose(ground_->corners, to_lolo_, hacker.body.point(), kFlank, dice_);
}

void Mission::look_into(Hacker& hacker, std::size_t place) {
    hacker.searching = place;
    hacker.route.go_straight();
    if (dice_.chance(0.6f)) hacker.route.choose(ground_->corners, ground_->places[place].distances, hacker.body.point(), kDetour, dice_);
}

// From one place to another, never in the same order, with a stop to look around here and there.
void Mission::search(Hacker& hacker, float dt) {
    const auto& places = ground_->places;
    if (hacker.looking > 0) {
        hacker.looking -= dt;
        return;
    }
    if (!hacker.body.walk(ground_->grid, hacker.route.way(places[hacker.searching].distances), hacker.speed * dt)) return;
    if (hacker.route.turns_aside()) {  // half way
        hacker.route.go_straight();
        if (dice_.chance(0.4f)) hacker.looking = dice_.between(0.3f, 1.0f);
        return;
    }
    hacker.looking = dice_.between(0.2f, 1.2f);
    hacker.searched |= 1u << hacker.searching;
    if (hacker.searched == (places.size() == 32 ? ~0u : (1u << places.size()) - 1)) hacker.searched = 1u << hacker.searching;
    if (places.size() == 1) return;
    // Rather a close one, and one that nobody else looks into.
    float best = -1;
    std::size_t next = hacker.searching;
    for (std::size_t i = 0; i < places.size(); ++i) {
        if (hacker.searched & (1u << i)) continue;
        float cost = (1 + places[i].distances[static_cast<std::size_t>(hacker.body.point())]) * dice_.between(0.5f, 1.5f) + dice_.between(0, 10);
        for (const Hacker& other : hackers_)
            if (&other != &hacker && other.alive() && other.searching == i) cost += 20;
        if (best >= 0 && cost >= best) continue;
        best = cost;
        next = i;
    }
    look_into(hacker, next);
}

std::optional<float> Mission::shoot(Vec3 origin, Vec3 direction, float max_distance, const Damage& damage) {
    if (state_ != State::Playing) return std::nullopt;
    Hacker* hit = nullptr;
    bool in_head = false;
    float nearest = max_distance;
    for (Hacker& hacker : hackers_) {
        if (!hacker.alive()) continue;
        const auto head = hacker.body.head_hit(origin, direction, hacker.spec().size);
        const auto body = hacker.body.body_hit(origin, direction, hacker.spec().size);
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
    if (hit->kind != HackerKind::Boss) hit->aiming = 0;  // they must aim again
    const int taken = damage.at(nearest, in_head);
    hit->health = std::max(0, hit->health - taken);
    hit->headless = !hit->alive() && in_head && damage.severs;
    if (hit->carries_lolo) hit->shaken += taken;
    if (hit->carries_lolo && (!hit->alive() || hit->shaken >= hit->spec().grip)) {
        hit->carries_lolo = false;  // Lolo is where the kidnapper was
        hit->grabbing = 0;
        hit->stunned = kDropped;
    }
    return nearest;
}

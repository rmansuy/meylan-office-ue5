#include "game/mission.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "game/archive.h"
#include "game/cover.h"
#include "game/escort.h"
#include "game/scatter.h"

namespace {

struct Member {
    HackerKind kind;
    bool armed = false;
};
constexpr Member kOne{HackerKind::Regular}, kFast{HackerKind::Runner}, kBig{HackerKind::Brute};
constexpr Member kPistol{HackerKind::Regular, true}, kShotgun{HackerKind::Brute, true}, kBoss{HackerKind::Boss, true};

// Who is in each truck, in the order they get out.
const std::vector<Member> kWaves[] = {
    {kOne, kPistol, kPistol},
    {kPistol, kFast, kPistol, kFast, kPistol},
    {kFast, kPistol, kBig, kPistol, kFast, kPistol, kShotgun},
    {kFast, kPistol, kPistol, kShotgun, kOne, kFast, kBig, kPistol, kBoss},
};
// In a hunt, they come one after the other, without end.
constexpr Member kTeam[] = {kPistol, kPistol, kShotgun, kPistol};
constexpr int kHuntWave = 3;              // they walk as fast as in this one
constexpr float kReplaced = 3.0f;         // seconds
constexpr float kAfterPlayer = 2.5f;      // metres, behind the player who carries Lolo

constexpr float kBeforeFirstWave = 1.0f;
constexpr float kBetweenWaves = 3.0f;     // once the last truck is gone
constexpr float kBetweenHackers = 1.2f;
constexpr float kByTheBack = 0.35f;       // how many of them take the back door

constexpr float kHackerSpeed = 2.4f;
constexpr float kFasterPerWave = 0.2f;

constexpr float kReach = 0.9f;          // to hold Lolo
constexpr float kDropped = 1.5f;        // seconds before moving again, after dropping Lolo
constexpr float kRegroup = 0.2f;        // seconds between two looks at where the kidnapper is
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

constexpr float kHurry = 1.35f;         // times their speed, to their cover
constexpr float kCrouching = 5.0f;      // per second
constexpr float kNerves = 2.0f;         // seconds between two covers
constexpr float kOut = 1.0f;            // seconds out of it without seeing the player, before leaving
constexpr float kFireBack = 0.25f;      // seconds, for the ones who are hit
constexpr float kBlind = 0.5f;          // how often they shoot where the player has just hidden
constexpr float kUnseen = 60.0f;        // metres: a player behind a wall matters as much as another one so much further
constexpr float kGrudge = 3.0f;         // seconds against the one who wounds them
constexpr float kAlarm = 18.0f;         // metres: they hear the shots of the player
constexpr float kStoreys = 3.0f;        // a storey between muffles it: so many times further
constexpr float kHunters = 0.6f;        // how many of them come and see
constexpr float kHunt = 8.0f;           // seconds
constexpr float kHuntWay = 30.0f;       // metres on foot, at most

constexpr std::size_t kCorners = 40;
constexpr float kBetweenCorners = 4.0f;  // metres
constexpr float kDetour = 14.0f;    // metres, when they look for Lolo
constexpr float kNoHidingPlace = 6.0f;  // metres: they rather go where somebody could hide
constexpr float kLookAside = 1.1f;  // radians
constexpr float kFlank = 9.0f;      // when they know where Lolo is
constexpr float kNoMoreTurns = 5.0f;  // so close to Lolo, they go straight

float length(Vec3 v) { return std::sqrt(dot(v, v)); }

void calm(Hacker& hacker, float dt) {
    hacker.hurt = std::max(0.0f, hacker.hurt - 5 * dt);
    hacker.flash = std::max(0.0f, hacker.flash - dt / kFlashTime);
}

constexpr int kLolo = -1;            // in glides_
constexpr std::size_t kCrowd = 100;  // hackers, at most

}  // namespace

int Mission::waves() { return static_cast<int>(std::size(kWaves)); }

Mission::Mission(const Level& level, std::uint32_t seed, Kind kind) : dice_(seed), kind_(kind) {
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
    if (places.size() > 24) throw std::runtime_error("the map has more than 23 hiding_place");
    const int doors = grid.nearest(truck.way_in());
    if (doors < 0) throw std::runtime_error("nobody can walk from the end of the truck_path to lolo");
    Place to_truck = place(doors);

    std::optional<Place> axe;
    if (level.lolo_axe) {
        const int point = grid.nearest(level.lolo_axe->base);
        if (point < 0) throw std::runtime_error("lolo cannot walk to the axe");
        axe = place(point);
    }

    std::optional<Place> back_door;
    if (level.back_door) {
        const int point = grid.nearest(*level.back_door);
        if (point < 0) throw std::runtime_error("nobody can walk from the back_door to lolo");
        back_door = place(point);
    }

    std::vector<Place> corners;  // higher than the car park under the building
    for (int point : Scatter::points(grid, level.boxes, truck.way_in().y + 0.1f, kCorners, kBetweenCorners)) corners.push_back(place(point));
    std::erase_if(solids, [](const Box& box) { return box.glass; });
    ground_ = std::make_shared<const Ground>(Ground{std::move(solids), std::move(grid), home, level.lolo_yaw,
                                                    std::move(places), std::move(corners), std::move(to_truck), truck, std::move(axe), std::move(back_door)});
    restart();
}

void Mission::restart() {
    state_ = State::Playing;
    lolo_ = Lolo(ground_->grid, ground_->home, ground_->home_yaw);
    truck_ = ground_->away;
    hackers_.clear();
    gunshots_.clear();
    glides_.clear();
    to_lolo_ = ground_->places[0].distances;
    to_lolo_point_ = ground_->home;
    to_lolo_age_ = known_ = look_ = 0;
    players_.clear();
    player_seen_.reset();
    to_player_.clear();
    to_player_point_ = -1;
    to_player_age_ = 0;
    attacked_ = false;
    wave_ = to_send_ = sent_ = 0;
    wait_ = kBeforeFirstWave;
    if (kind_ == Kind::Waves) return;
    played_ = {lolo_.body().feet(), ground_->home_yaw};
    wave_ = kHuntWave;
    truck_.park();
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

std::optional<Vec3> Mission::player(int number) const {
    return number >= 0 && number < static_cast<int>(players_.size()) ? players_[static_cast<std::size_t>(number)] : std::nullopt;
}

// The closest one, but rather one that they see.
void Mission::choose_opponent(Hacker& hacker, float dt) {
    hacker.choosing -= dt;
    if (opponent(hacker) && hacker.choosing > 0) return;
    hacker.choosing = kLooking;
    const auto there = std::count_if(players_.begin(), players_.end(), [](const auto& one) { return one.has_value(); });
    hacker.against = -1;
    float closest = std::numeric_limits<float>::infinity();
    for (int i = 0; i < static_cast<int>(players_.size()); ++i) {
        const auto one = player(i);
        if (!one) continue;
        Vec3 way = *one - hacker.body.feet();
        way.y *= kStoreys;
        const float away = length(way) + (there > 1 && !sees(hacker, *one + Vec3{0, kChest, 0}, kSight) ? kUnseen : 0);
        if (away < closest) closest = away, hacker.against = i;
    }
}

void Mission::update(float dt, const Players& players) {
    gunshots_.clear();
    players_ = players;
    if (std::none_of(players.begin(), players.end(), [](const auto& one) { return one.has_value(); })) player_seen_.reset();
    to_player_age_ += dt;
    truck_.update(dt);  // it also leaves with Lolo, after the end
    if (state_ != State::Playing) return;
    if (kind_ == Kind::Hunt && !kidnapper()) lolo_.be_played(played_.feet, played_.yaw, ground_->grid.nearest(played_.feet), played_.down);

    to_lolo_age_ += dt;
    if (lolo_.body().point() != to_lolo_point_ && to_lolo_age_ > kFieldLifetime) {
        to_lolo_point_ = lolo_.body().point();
        to_lolo_ = ground_->grid.distances_to(to_lolo_point_);
        to_lolo_age_ = 0;
    }

    kind_ == Kind::Hunt ? fill_team(dt) : send_hackers(dt);
    if (state_ != State::Playing) return;
    look_for_lolo(dt);
    attacked_ = false;
    for (Hacker& hacker : hackers_) {
        calm(hacker, dt);
        hacker.stunned = std::max(0.0f, hacker.stunned - dt);
        choose_opponent(hacker, dt);
        const std::optional<Vec3> player = opponent(hacker);
        if (!player) {
            hacker.aiming = 0;
            hacker.bullets = 0;
            hacker.tactic = Hacker::Tactic::None;
        }
        hacker.unhurried -= dt;
        hacker.hunting -= dt;
        const bool down = hacker.low && hacker.tactic == Hacker::Tactic::Covered;
        hacker.crouch = std::clamp(hacker.crouch + (down ? kCrouching : -kCrouching) * dt, 0.0f, 1.0f);
        if (!hacker.alive())
            hacker.fallen += dt;
        else if (hacker.stunned == 0 && !(player && use_cover(*player, hacker, dt)) && !(hacker.armed && player && aim_at(*player, hacker, dt)))
            move_hacker(hacker, dt);
        if (state_ != State::Playing) break;
    }
    if (state_ == State::Lost) {  // in the truck, which leaves
        std::erase_if(hackers_, [](const Hacker& h) { return h.carries_lolo; });
        truck_.leave();
        return;
    }
    std::erase_if(hackers_, [](const Hacker& h) { return h.fallen > kBodyLifetime; });

    if (kind_ == Kind::Waves && !kidnapper()) lolo_.update(ground_->grid, ground_->places, ground_->corners, to_lolo_, hackers_, dice_, dt, ground_->axe ? &*ground_->axe : nullptr);
}

void Mission::send_hackers(float dt) {
    if (to_send_ == 0 && hackers_left() > 0) return;  // the wave is fighting
    if (to_send_ == 0 && wave_ == waves()) {
        state_ = State::Won;  // nobody is left to drive the truck away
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
    const Member& member = wave[wave.size() - static_cast<std::size_t>(to_send_)];
    send(member.kind, member.armed);
    --to_send_;
    wait_ = to_send_ > 0 ? kBetweenHackers : kBetweenWaves;
}

void Mission::fill_team(float dt) {
    if (std::count_if(hackers_.begin(), hackers_.end(), [](const Hacker& h) { return h.alive(); }) >= team_) return;
    wait_ -= dt;
    if (wait_ > 0) return;
    const Member& member = kTeam[static_cast<std::size_t>(sent_) % std::size(kTeam)];
    send(member.kind, member.armed);
    wait_ = sent_ < team_ ? kBetweenHackers : kReplaced;
}

Hacker& Mission::send(HackerKind kind, bool armed) {
    Hacker hacker;
    hacker.kind = kind;
    hacker.armed = armed;
    hacker.body = Character(ground_->grid, ground_->truck.point);
    hacker.number = sent_;
    // Not all at the same speed, so that they do not walk in step.
    hacker.speed = (kHackerSpeed + kFasterPerWave * static_cast<float>(wave_ - 1) + dice_.between(0, 0.45f)) * hacker.spec().speed * DifficultySpec::of(difficulty_).speed;
    hacker.health = hacker.spec().health;
    // Many look at the desk first: everybody knows that Lolo works there.
    look_into(hacker, dice_.chance(0.4f) ? 0 : dice_.below(spots()));
    if (ground_->back_door && dice_.chance(kByTheBack)) hacker.route.go_by(*ground_->back_door);
    hackers_.push_back(hacker);
    ++sent_;
    return hackers_.back();
}

void Mission::follow(const Played& lolo, int hackers) {
    played_ = lolo;
    team_ = hackers;
    if (lolo.down) known_ = kMemory;  // they have all heard it
}

void Mission::report() {
    if (known_ == 0)
        for (Hacker& hacker : hackers_) close_in(hacker);
    known_ = kMemory;
}

void Mission::release_lolo() {
    for (Hacker& hacker : hackers_)
        if (hacker.carries_lolo) let_go(hacker);
}

void Mission::take_away() {
    state_ = State::Lost;
    truck_.leave();
}

Vec3 Mission::standing_room(Vec3 near) const {
    const int point = ground_->grid.nearest(near);
    return ground_->grid.position(point >= 0 ? point : lolo_.body().point());
}

void Mission::let_go(Hacker& hacker) {
    hacker.carries_lolo = false;  // Lolo is where the kidnapper was
    hacker.grabbing = 0;
    hacker.stunned = kDropped;
}

// The hackers talk to each other: when one of them sees Lolo, they all know.
void Mission::look_for_lolo(float dt) {
    known_ = std::max(0.0f, known_ - dt);
    look_ -= dt;
    if (look_ > 0) return;
    look_ = kLooking;
    for (const Hacker& hacker : hackers_)
        if (hacker.alive() && sees_lolo(hacker)) return report();
}

bool Mission::sees_lolo(const Hacker& hacker) const {
    return to_lolo_[static_cast<std::size_t>(hacker.body.point())] < kHearing || sees(hacker, lolo_.chest(), kSight);
}

bool Mission::sees(const Hacker& hacker, Vec3 place, float far) const {
    const Vec3 eyes = hacker.body.feet() + Vec3{0, (kEyes - hacker.lower()) * hacker.spec().size, 0};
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
    const bool holds_lolo = !kidnapper() && can_be_held() && length(hacker.body.feet() - lolo_.body().feet()) <= kReach;
    if (hacker.carries_lolo || holds_lolo || (kidnapper() && hacker.shields)) {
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
        const bool saw = hacker.sees_player;
        hacker.sees_player = sees(hacker, chest, gun.range);
        if (hacker.sees_player) notice_player(player);
        // The player has just hidden: they shoot there all the same.
        if (saw && !hacker.sees_player && hacker.aiming > 0 && hacker.bullets == 0 && dice_.chance(kBlind)) hacker.bullets = gun.burst;
    }
    if (hacker.bullets == 0 && (!hacker.sees_player || hacker.ready > 0)) {
        hacker.aiming = 0;
        return false;
    }
    if (hacker.sees_player) hacker.target = hacker.shooting() ? hacker.target + (chest - hacker.target) * std::min(1.0f, kFollowing * dt) : chest;
    hacker.body.look_at(hacker.target);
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
    if (hacker.bullets > 0) return;
    hacker.tactic = Hacker::Tactic::None;
    if (dice_.chance(hacker.spec().careful)) take_cover(hacker);
}

void Mission::notice_player(Vec3 place) { player_seen_ = place; }

void Mission::hear_shot(Vec3 from, int shooter) {
    if (state_ != State::Playing) return;
    bool heard = false;
    for (Hacker& hacker : hackers_) {
        if (!hacker.alive() || !hacker.armed || hacker.hunting > 0) continue;
        Vec3 way = hacker.body.feet() - from;
        way.y *= kStoreys;
        if (length(way) > kAlarm) continue;
        heard = true;
        if (hacker.tactic == Hacker::Tactic::None && dice_.chance(kHunters)) hacker.hunting = kHunt;
    }
    if (const auto one = player(shooter); heard && one) notice_player(*one);
}

void Mission::take_cover(Hacker& hacker) {
    const std::optional<Vec3> player = opponent(hacker);
    if (!player || kidnapper() || hacker.unhurried > 0 || hacker.carries_lolo || hacker.tactic != Hacker::Tactic::None) return;
    std::vector<Vec3> taken;
    for (const Hacker& other : hackers_)
        if (&other != &hacker && other.alive() && other.tactic != Hacker::Tactic::None)
            taken.push_back(ground_->grid.position(other.path.empty() ? other.body.point() : other.path.front()));
    const auto cover = Cover::find(ground_->grid, ground_->walls, hacker.body.point(), *player + Vec3{0, kEyes, 0}, hacker.spec().size, taken, dice_);
    hacker.unhurried = kNerves;
    if (!cover) return;
    hacker.tactic = Hacker::Tactic::ToCover;
    hacker.path = cover->way_in();
    hacker.way_out = cover->way_out();
    hacker.low = cover->low();
    hacker.aiming = 0;
    hacker.bullets = 0;
    hacker.looking = 0;
}

// They run there, wait, come out to shoot, and pull_trigger() sends them back.
bool Mission::use_cover(Vec3 player, Hacker& hacker, float dt) {
    using Tactic = Hacker::Tactic;
    if (hacker.tactic == Tactic::None) return false;
    if (kidnapper() || length(hacker.body.feet() - lolo_.body().feet()) <= kReach) {  // Lolo is what matters
        hacker.path.clear();
        hacker.tactic = Tactic::None;
        return false;
    }
    if (hacker.tactic == Tactic::ToCover) {
        if (!hacker.body.follow(ground_->grid, hacker.path, hacker.speed * kHurry * dt)) return true;
        hacker.tactic = Tactic::Covered;
        hacker.waiting = dice_.between(0.7f, 1.7f) * DifficultySpec::of(difficulty_).aiming;
        hacker.glance = kLooking;
        return true;
    }
    if (hacker.tactic == Tactic::Covered) {
        hacker.body.look_at(player_seen_.value_or(player));
        hacker.waiting -= dt;
        hacker.glance -= dt;
        if (hacker.glance <= 0) {  // the player came around: no time to lose
            hacker.glance = kLooking;
            if (sees(hacker, player + Vec3{0, kChest, 0}, hacker.gun().range)) hacker.waiting = std::min(hacker.waiting, kFireBack);
        }
        if (hacker.waiting > 0) return true;
        hacker.unhurried = kNerves;
        if (!hacker.armed) {  // on their way again, by another one
            hacker.tactic = Tactic::None;
            close_in(hacker);
            return false;
        }
        hacker.tactic = Tactic::Peeking;
        hacker.path = hacker.way_out;
        hacker.waiting = kOut;
        hacker.ready = hacker.glance = 0;
        hacker.unhurried = 0;
        hacker.sees_player = false;
    }
    if (aim_at(player, hacker, dt)) return true;
    if (hacker.tactic != Tactic::Peeking) return hacker.tactic != Tactic::None;
    if (!hacker.body.follow(ground_->grid, hacker.path, hacker.speed * dt)) return true;
    hacker.waiting -= dt;
    if (hacker.waiting > 0) return true;
    hacker.tactic = Tactic::None;  // the player is gone: let us go and see
    hacker.hunting = kHunt;
    return false;
}

// Goes where the player was last seen or heard.
bool Mission::hunt(Hacker& hacker, float dt) {
    if (!hacker.armed || hacker.hunting <= 0 || !player_seen_) return false;
    if (to_player_.empty() || to_player_age_ > kFieldLifetime) {
        const int point = ground_->grid.nearest(*player_seen_);
        to_player_age_ = 0;
        if (point >= 0 && point != to_player_point_) {
            to_player_ = ground_->grid.distances_to(point);
            to_player_point_ = point;
        }
    }
    if (to_player_.empty() || to_player_[static_cast<std::size_t>(hacker.body.point())] > kHuntWay) {
        hacker.hunting = 0;
        return false;
    }
    hacker.looking = 0;
    if (!hacker.body.walk(ground_->grid, to_player_, hacker.speed * dt)) return true;
    hacker.hunting = 0;
    look_around(hacker, dice_.between(0.8f, 1.6f));
    return true;
}

void Mission::look_around(Hacker& hacker, float seconds) {
    hacker.looking = hacker.look_time = seconds;
    hacker.facing = hacker.body.yaw();
}

// They come as fast as they can, then walk with the one who carries Lolo, between them and the player. The
// ones without a gun are in front: the others shoot.
void Mission::guard(Hacker& hacker, const Hacker& carrier, float dt) {
    hacker.looking = 0;
    const NavGrid& grid = ground_->grid;
    if (to_lolo_[static_cast<std::size_t>(hacker.body.point())] > Escort::kAround) {
        hacker.path.clear();
        hacker.regroup = 0;
        hacker.body.walk(grid, to_lolo_, hacker.speed * kHurry * dt);
        return;
    }
    hacker.regroup -= dt;
    if (hacker.regroup <= 0) {
        hacker.regroup = kRegroup;
        int rank = 0;
        std::vector<int> taken;
        for (const Hacker& other : hackers_) {
            if (&other == &hacker || &other == &carrier || !other.alive()) continue;
            const bool before = other.armed != hacker.armed ? !other.armed : other.number < hacker.number;
            rank += before;
            if (before) taken.push_back(other.path.empty() ? other.body.point() : other.path.front());
        }
        hacker.shields = rank == 0 && hacker.kind != HackerKind::Boss;
        if (const auto player = opponent(hacker); player && sees(hacker, *player + Vec3{0, kChest, 0}, kSight)) notice_player(*player);
        // Where the kidnapper will be when they get there.
        const Vec3 ahead = Vec3{std::sin(carrier.body.yaw()), 0, -std::cos(carrier.body.yaw())} * (carrier.spec().carrying * kRegroup);
        hacker.path = Escort::way(grid, hacker.body.point(), carrier.body, Escort::place(carrier.body, rank, player_seen_) + ahead, taken);
    }
    if (hacker.path.empty()) {
        if (player_seen_) hacker.body.look_at(*player_seen_);
        return;
    }
    // Not faster than needed: they arrive with the others.
    const float left = length(grid.position(hacker.path.front()) - hacker.body.feet());
    hacker.body.follow(grid, hacker.path, std::min(carrier.spec().carrying + left * 2, hacker.speed * kHurry) * dt);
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
    if (const Hacker* carrier = kidnapper()) return guard(hacker, *carrier, dt);
    if (played_.taken && away < kAfterPlayer) return hacker.body.look_at(lolo_.body().feet());
    if (away > kReach) {
        hacker.grabbing = std::max(0.0f, hacker.grabbing - dt);
        if (hunt(hacker, dt)) return;
        if (known_ > 0) {
            if (to_lolo_[static_cast<std::size_t>(hacker.body.point())] < kNoMoreTurns) hacker.route.go_straight();
            if (hacker.body.walk(grid, hacker.route.way(to_lolo_), hacker.speed * dt)) hacker.route.go_straight();
        } else
            search(hacker, dt);
        return;
    }
    if (!can_be_held()) return hacker.body.look_at(lolo_.body().feet());
    attacked_ = true;
    hacker.body.look_at(lolo_.body().feet());
    hacker.grabbing += dt;
    if (hacker.grabbing < hacker.spec().struggle) return;
    hacker.carries_lolo = true;
    for (Hacker& other : hackers_) {
        other.regroup = 0;
        other.shields = false;
    }
    hacker.shaken = 0;
    lolo_.be_carried(hacker.body);
}

// Lolo has just been seen: some run straight there, the others come from another side.
void Mission::close_in(Hacker& hacker) {
    hacker.looking = 0;
    hacker.route.go_straight();
    if (dice_.chance(0.4f)) hacker.route.choose(ground_->corners, to_lolo_, hacker.body.point(), kFlank, dice_);
}

const Place& Mission::spot(std::size_t number) const {
    const auto& places = ground_->places;
    return number < places.size() ? places[number] : ground_->corners[number - places.size()];
}

void Mission::look_into(Hacker& hacker, std::size_t number) {
    hacker.searching = number;
    hacker.route.go_straight();
    if (dice_.chance(0.6f)) hacker.route.choose(ground_->corners, spot(number).distances, hacker.body.point(), kDetour, dice_);
}

// All over the building, from one spot to another, never in the same order, with a stop to look around here and there.
void Mission::search(Hacker& hacker, float dt) {
    if (hacker.looking > 0) {  // to the left, then to the right
        hacker.looking = std::max(0.0f, hacker.looking - dt);
        hacker.body.look_to(hacker.facing + kLookAside * std::sin(2 * std::numbers::pi_v<float> * hacker.looking / hacker.look_time));
        return;
    }
    if (!hacker.body.walk(ground_->grid, hacker.route.way(spot(hacker.searching).distances), hacker.speed * dt)) return;
    if (hacker.route.turns_aside()) {  // half way
        hacker.route.go_straight();
        if (dice_.chance(0.4f)) look_around(hacker, dice_.between(0.6f, 1.2f));
        return;
    }
    look_around(hacker, dice_.between(0.7f, 1.5f));
    const auto bit = [](std::size_t number) { return std::uint64_t{1} << number; };
    hacker.searched |= bit(hacker.searching);
    if (hacker.searched == ~std::uint64_t{0} >> (64 - spots())) hacker.searched = bit(hacker.searching);
    if (spots() == 1) return;
    // Rather a close one, and one that nobody else looks into.
    float best = -1;
    std::size_t next = hacker.searching;
    for (std::size_t i = 0; i < spots(); ++i) {
        if (hacker.searched & bit(i)) continue;
        float cost = (1 + spot(i).distances[static_cast<std::size_t>(hacker.body.point())]) * dice_.between(0.5f, 1.5f) + dice_.between(0, 10);
        if (i >= ground_->places.size()) cost += kNoHidingPlace;
        for (const Hacker& other : hackers_)
            if (&other != &hacker && other.alive() && other.searching == i) cost += 20;
            else if (&other != &hacker && (other.searched & bit(i))) cost += 6;
        if (best >= 0 && cost >= best) continue;
        best = cost;
        next = i;
    }
    look_into(hacker, next);
}

std::optional<float> Mission::shoot(Vec3 origin, Vec3 direction, float max_distance, const Damage& damage, int shooter) {
    if (state_ != State::Playing) return std::nullopt;
    Hacker* hit = nullptr;
    bool in_head = false;
    float nearest = max_distance;
    for (Hacker& hacker : hackers_) {
        if (!hacker.alive()) continue;
        const auto head = hacker.body.head_hit(origin, direction, hacker.spec().size, hacker.lower());
        const auto body = hacker.body.body_hit(origin, direction, hacker.spec().size, hacker.lower());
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
    wound(*hit, damage.at(nearest, in_head), in_head && damage.severs, shooter);
    return nearest;
}

void Mission::hurt(int number, int damage, bool headless, int shooter) {
    if (state_ != State::Playing) return;
    const auto found = std::find_if(hackers_.begin(), hackers_.end(), [&](const Hacker& hacker) { return hacker.number == number; });
    if (found != hackers_.end() && found->alive()) wound(*found, damage, headless, shooter);
}

void Mission::wound(Hacker& hacker, int damage, bool headless, int shooter) {
    hacker.hurt = 1;
    if (hacker.kind != HackerKind::Boss) hacker.aiming = 0;  // they must aim again
    hacker.health = std::max(0, hacker.health - damage);
    hacker.headless = !hacker.alive() && headless;
    if (hacker.carries_lolo) hacker.shaken += damage;
    if (hacker.carries_lolo && (!hacker.alive() || hacker.shaken >= hacker.spec().grip)) let_go(hacker);
    const std::optional<Vec3> by = player(shooter);
    if (!hacker.alive() || !by) return;
    notice_player(*by);
    hacker.against = shooter;  // and not another one for a while
    hacker.choosing = kGrudge;
    hacker.ready = std::min(hacker.ready, kFireBack);
    if (hacker.tactic == Hacker::Tactic::None && dice_.chance(hacker.spec().careful)) take_cover(hacker);
}

void Mission::sync(Archive& data) {
    data.sync_choice(state_, static_cast<State>(static_cast<int>(State::Lost) + 1));
    for (int* value : {&wave_, &to_send_, &sent_}) data.sync_short(*value);
    data.sync(attacked_);
    bool known = seen();
    data.sync(known);
    truck_from_ = truck_.rolled();
    truck_.sync(data);
    truck_to_ = truck_.rolled();

    std::map<int, Glide> glides;
    const auto follow = [&](int number, Character& body, bool there) {
        const Vec3 from = body.feet();
        const float yaw = body.yaw();
        body.sync(data);
        glides[number] = there ? Glide(from, yaw, body.feet(), body.yaw()) : Glide(body.feet(), body.yaw(), body.feet(), body.yaw());
    };
    Character lolo = lolo_.body();
    lolo_.sync(data);
    glides[kLolo] = Glide(lolo.feet(), lolo.yaw(), lolo_.body().feet(), lolo_.body().yaw());

    std::vector<Hacker> before;
    if (data.reading()) before = hackers_;
    hackers_.resize(data.sync_count(hackers_.size(), kCrowd));
    for (Hacker& hacker : hackers_) {
        int number = hacker.number;
        data.sync_short(number);
        bool there = false;
        if (data.reading()) {
            const auto found = std::find_if(before.begin(), before.end(), [&](const Hacker& one) { return one.number == number; });
            there = found != before.end();
            hacker = there ? *found : Hacker{};
            hacker.number = number;
        }
        const int health = hacker.health;
        data.sync_choice(hacker.kind, static_cast<HackerKind>(static_cast<int>(HackerKind::Boss) + 1));
        data.sync_short(hacker.health);
        if (there && hacker.health < health) hacker.hurt = 1;
        follow(number, hacker.body, there);
        bool aims = hacker.aiming > 0, shoots = hacker.bullets > 0;
        for (bool* value : {&hacker.headless, &hacker.carries_lolo, &hacker.armed, &aims, &shoots}) data.sync(*value);
        data.sync_part(hacker.crouch);
        data.sync(hacker.fallen);
        if (!data.reading()) continue;
        hacker.aiming = aims ? 1.0f : 0.0f;
        hacker.bullets = shoots ? 1 : 0;
    }
    if (!data.reading()) return;
    known_ = known ? 1.0f : 0.0f;
    glides_ = std::move(glides);
}

void Mission::fade(float dt) {
    gunshots_.clear();
    for (Hacker& hacker : hackers_) calm(hacker, dt);
    lolo_.lower_fist(dt);
}

void Mission::glide(float part) {
    const auto move = [&](int number, Character& body) {
        if (const auto found = glides_.find(number); found != glides_.end()) body.put(found->second.place(part), found->second.yaw(part));
    };
    move(kLolo, lolo_.body());
    for (Hacker& hacker : hackers_) move(hacker.number, hacker.body);
    truck_.put(truck_from_ + (truck_to_ - truck_from_) * std::min(part, 1.0f));
}

void Mission::show(const std::vector<Gunshot>& gunshots, bool punched) {
    gunshots_ = gunshots;
    for (const Gunshot& shot : gunshots_)
        for (Hacker& hacker : hackers_)
            if (hacker.number == shot.hacker) hacker.flash = 1;
    if (punched) lolo_.strike();
}

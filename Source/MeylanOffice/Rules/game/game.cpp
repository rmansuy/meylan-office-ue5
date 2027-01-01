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
constexpr Vec3 kBlood{0.30f, 0.004f, 0.006f};
constexpr float kLookingDown = -0.45f;  // from the helicopter
constexpr float kArm = 1.2f;          // metres: to take the axe
constexpr float kNews = 5.0f;
constexpr float kNoticed = 5.0f;      // metres: the name of a pickup is written
constexpr Vec3 kPickupMiddle{0, 0.12f, 0};
constexpr float kLostBullet = 60.0f;  // metres: it goes to the sky
constexpr float kFallTime = 0.7f;     // seconds, once they are down
constexpr float kEyesDown = 0.35f;
constexpr float kSteering = 3.0f;  // under the parachute
constexpr float kShakeTime = 0.6f;  // seconds
constexpr float kShakeFelt = 16.0f; // metres
constexpr float kShake = 0.035f;    // radians
constexpr float kBlastBreaks = 5.0f;   // metres
constexpr float kBlastPower = 520.0f;  // on what it touches, less and less until there
constexpr float kBeyond = 10.0f;   // how far from where the others walk the player may go

}  // namespace

Game::Game(Level level, std::uint32_t seed) : level_(std::move(level)), flood_(level_), solids_(level_.solids()), wreckage_(level_) {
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

void Game::set_difficulty(Difficulty difficulty) {
    difficulty_ = difficulty;
    if (mission_) mission_->set_difficulty(difficulty);
}

bool Game::won() const { return !health_.down() && mission_ && mission_->state() == Mission::State::Won; }

bool Game::lost() const { return health_.down() || (mission_ && mission_->state() == Mission::State::Lost); }

void Game::restart() {
    if (mission_) mission_->restart();
    impacts_.clear();
    hits_.clear();
    stray_.clear();
    gunfire_.clear();
    health_ = {};
    ride_ = Ride(level_);
    fallen_ = 0;
    if (!broken_.empty() || wreckage_.count() > 0) solids_ = level_.solids();
    wreckage_.restart(level_);
    broken_.clear();
    feet_ = level_.player_start;
    arrival_ = level_.player_drop > 0 ? Arrival(feet_, level_.player_yaw, level_.player_drop) : Arrival();
    if (arrival_.flying()) feet_ = arrival_.seat();
    yaw_ = level_.player_yaw;
    pitch_ = arrival_.flying() ? kLookingDown : 0;
    fall_speed_ = 0;
    arsenal_ = {};
    grenades_ = {};
    pickups_ = Pickups(level_.pickups);
    shaken_ = 0;
    news_ = 0;
    shots_ = 0;
    weapon_ = {};
    climbing_ = 0;
    elapsed_ = 0;
    on_ground_ = false;
}

Camera Game::camera() const {
    return {feet_ + Vec3{0, kEyes + (kEyesDown - kEyes) * fallen_ * fallen_ - climbing_, 0},
            yaw_ + kShake * shaken_ * shaken_ * std::sin(elapsed_ * 61), std::clamp(pitch_ + kShake * shaken_ * shaken_ * std::sin(elapsed_ * 47), -kMaxPitch, kMaxPitch)};
}

void Game::update(const Controls& asked, float dt) {
    hits_.clear();
    stray_.clear();
    gunfire_.clear();
    wreckage_.forget_news();
    if (asked.restart) {
        restart();
        return;
    }
    // After a long pause (window dragged...), a big step would go through the walls.
    dt = std::min(dt, 1.0f / 30);
    if (!won() && !lost()) elapsed_ += dt;
    if (won()) ride_.update(dt);
    Controls controls = asked;
    if (ride_.on()) controls = {};  // the player is on the motorbike
    if (health_.down()) {  // only the eyes move, and the hackers go on without the player
        controls = {};
        controls.turn = asked.turn;
        controls.look_up = asked.look_up;
        fallen_ = std::min(1.0f, fallen_ + dt / kFallTime);
        if (mission_) mission_->update(dt);
    } else if (mission_) {
        mission_->update(dt, arrival_.flying() ? std::nullopt : std::optional(feet_));
        gunfire_ = mission_->gunshots();
        for (Gunshot& shot : gunfire_) be_shot(shot);
    }
    health_.update(dt);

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
    news_ = std::max(0.0f, news_ - dt);
    look_for_axe();
    look_for_pickups(dt);
    weapon_.update(controls.turn, pitch_ - pitch_before, on_ground_ && dt > 0 ? moved / dt : 0, dt);

    if (arsenal_.update({controls.shoot, controls.reload, controls.take, controls.next_weapon}, dt)) arsenal_.spec().reach > 0 ? strike() : shoot();
    update_grenades(controls.grenade, dt > 0 ? (feet_ - before) * (1 / dt) : Vec3{}, dt);
    clear_away();
}

void Game::update_grenades(bool toss, Vec3 carried, float dt) {
    shaken_ = std::max(0.0f, shaken_ - dt / kShakeTime);
    if (mission_) {
        grenades_.start_wave(mission_->wave());
        arsenal_.start_wave(mission_->wave());
    }
    if (toss && arrival_.phase() != Arrival::Phase::Aboard && !won() && !lost()) {
        const Camera eyes = camera();
        grenades_.toss(eyes.position, eyes.forward(), carried);
    }
    // They go through the windows, not through the walls.
    for (const Grenades::Grenade& grenade : grenades_.flying()) {
        const float far = std::sqrt(dot(grenade.speed, grenade.speed));
        if (far < 4) continue;
        const Vec3 way = grenade.speed * (1 / far);
        const auto wall = wall_ahead(grenade.place, way);
        if (wall && !wall->truck && solids_[wall->what].glass && wall->distance < far * dt + 0.1f) strike(*wall, grenade.place, way, 0, hits_);
    }
    grenades_.update(solids_, dt);
    for (const Vec3& place : grenades_.blasts()) blow_up(place);
}

bool Game::open_between(Vec3 from, Vec3 to) const {
    const Vec3 way = to - from;
    const float far = std::sqrt(dot(way, way));
    if (far < 0.05f) return true;
    const auto wall = wall_ahead(from, way * (1 / far));
    return !wall || wall->distance > far - 0.05f;
}

void Game::blow_up(Vec3 ground) {
    const Vec3 place = ground + Vec3{0, 0.25f, 0};
    // The windows first: they stop nothing.
    for (std::size_t i = solids_.size(); i-- > 0;) {
        if (!solids_[i].glass) continue;
        const Vec3 middle = (solids_[i].min + solids_[i].max) * 0.5f, way = middle - place;
        const float far = std::sqrt(dot(way, way));
        if (far > Grenades::kBreaks || far < 0.05f) continue;
        const auto wall = wall_ahead(place, way * (1 / far));
        if (wall && !wall->truck && wall->what == i) strike(*wall, place, way * (1 / far), 0, hits_);
    }
    break_around(place);
    if (mission_) {
        mission_->hear_shot(place);
        const std::vector<Hacker> all = mission_->hackers();
        for (const Hacker& hacker : all) {
            if (!hacker.alive()) continue;
            const Vec3 chest = hacker.body.feet() + Vec3{0, (1.2f - hacker.lower()) * hacker.spec().size, 0}, way = chest - place;
            const float far = std::sqrt(dot(way, way));
            const int damage = Grenades::damage(far);
            if (damage == 0 || (!open_between(place, chest) && !open_between(place, hacker.body.feet() + Vec3{0, 0.3f, 0}))) continue;
            mission_->hurt(hacker.number, damage, far < Grenades::kSevers);
            const Vec3 along = far > 0.05f ? way * (1 / far) : Vec3{0, 1, 0};
            hits_.push_back({chest, along * -1.0f, along, HitKind::Hacker, kBlood});
        }
    }
    const Vec3 chest = feet_ + Vec3{0, 1.1f, 0}, way = chest - place;
    const float far = std::sqrt(dot(way, way));
    shaken_ = std::max(shaken_, std::clamp(1 - far / kShakeFelt, 0.0f, 1.0f));
    if (const int damage = Grenades::damage_to_player(far); damage > 0 && !health_.down() && (open_between(place, chest) || open_between(place, feet_ + Vec3{0, 0.3f, 0}))) health_.hurt(damage, place);
}

// What a wall hides stays whole; the other furniture hides nothing.
void Game::break_around(Vec3 place) {
    for (std::size_t i = 0; i < level_.fragiles.size(); ++i) {
        const Fragile& fragile = level_.fragiles[i];
        const float away = fragile.away(place);
        if (away > kBlastBreaks || wreckage_.state(i) != Wreckage::State::Whole) continue;
        const Vec3 way = fragile.middle() - place, half = (fragile.room.max - fragile.room.min) * 0.5f;
        const float far = std::sqrt(dot(way, way));
        if (far > 0.05f)
            if (const auto wall = wall_ahead(place, way * (1 / far)); wall && !wall->truck && wall->distance < far - std::sqrt(dot(half, half)) - 0.05f)
                if (!Wreckage::owner(level_, solids_[wall->what])) continue;
        wreckage_.hurt(level_, i, static_cast<int>(kBlastPower * (1 - away / kBlastBreaks)), far > 0.05f ? way * (1 / far) : Vec3{0, 1, 0});
    }
}

void Game::clear_away() {
    const auto same = [](Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    for (const Wreckage::Break& one : wreckage_.news()) {
        if (wreckage_.state(one.what) != Wreckage::State::Gone) continue;
        const Fragile& fragile = level_.fragiles[one.what];
        for (std::size_t block : fragile.blocks)
            std::erase_if(solids_, [&](const Box& box) { return same(box.min, level_.boxes[block].min) && same(box.max, level_.boxes[block].max); });
        // The marks of the bullets go with it.
        const Vec3 edge{0.03f, 0.03f, 0.03f};
        std::erase_if(impacts_, [&](const Hit& hit) { return !fragile.blocks.empty() && fragile.room.overlaps(hit.place - edge, hit.place + edge); });
    }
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
    if (mission_) mission_->hear_shot(eyes.position);
    const WeaponSpec& weapon = arsenal_.spec();
    const Vec3 ahead = eyes.forward(), right = eyes.right(), up = eyes.up();
    for (int i = 0; i < weapon.pellets; ++i) {
        const float far = weapon.spread * std::sqrt(dice_.between(0, 1)), turn = dice_.between(0, 2 * std::numbers::pi_v<float>);
        shoot(eyes.position, normalize(ahead + right * (far * std::cos(turn)) + up * (far * std::sin(turn))), weapon.damage);
    }
}

// The axe is wide: whoever stands in front of it is hit, a little on the side too.
void Game::strike() {
    ++shots_;
    const Camera eyes = camera();
    const WeaponSpec& axe = arsenal_.spec();
    if (mission_)
        for (float aside : {0.0f, 0.15f, -0.15f, 0.3f, -0.3f, 0.45f, -0.45f}) {
            const Vec3 way = normalize(eyes.forward() + eyes.right() * aside);
            const auto wall = wall_ahead(eyes.position, way);
            const auto distance = mission_->shoot(eyes.position, way, wall ? std::min(wall->distance, axe.reach) : axe.reach, axe.damage);
            if (!distance) continue;
            hits_.push_back({eyes.position + way * *distance, way * -1.0f, way, HitKind::Hacker, kBlood});
            return;
        }
    const auto wall = wall_ahead(eyes.position, eyes.forward());
    if (!wall || wall->distance > axe.reach) return;
    const std::vector<Hit> marks = impacts_;
    strike(*wall, eyes.position, eyes.forward(), axe.damage.body, hits_);
    impacts_ = marks;  // the ones of bullets
}

void Game::look_for_axe() {
    if (!level_.axe || arsenal_.has(WeaponKind::Axe) || health_.down()) return;
    const Vec3 way = level_.axe->base - feet_;
    if (std::hypot(way.x, way.z) > kArm || std::abs(way.y) > 0.5f) return;
    if (!sees(level_.axe->base + Vec3{0, 0.4f, 0})) return;  // on the other side of a wall
    arsenal_.find_axe();
    news_ = kNews;
}

bool Game::sees(Vec3 place) const {
    const Vec3 eyes = camera().position, sight = place - eyes;
    const float far = std::sqrt(dot(sight, sight));
    const auto wall = wall_ahead(eyes, sight * (1 / far));
    return !wall || wall->distance > far;
}

void Game::look_for_pickups(float dt) {
    pickups_.update(mission_ ? mission_->wave() : 0, dt);
    if (health_.down() || arrival_.flying()) return;
    for (std::size_t i = 0; i < pickups_.places().size(); ++i) {
        const PickupPlace& item = pickups_.places()[i];
        const Vec3 way = item.base - feet_;
        // On the floor, on a desk or on a shelf.
        if (!pickups_.there(i) || std::hypot(way.x, way.z) > kArm || way.y < -0.5f || way.y > kEyes || !sees(item.base + kPickupMiddle)) continue;
        if (use(item.kind)) pickups_.take(i);
    }
}

bool Game::use(PickupKind kind) {
    switch (kind) {
    case PickupKind::FirstAid:
        if (health_.left() >= Health::kFull) return false;
        health_.heal();
        return true;
    case PickupKind::Vest:
        if (health_.vest() >= Health::kVest) return false;
        health_.put_on_vest();
        return true;
    case PickupKind::Ammo:
        if (!arsenal_.needs_ammo()) return false;
        arsenal_.find_ammo();
        return true;
    case PickupKind::Grenades:
        if (!grenades_.needs_more()) return false;
        grenades_.find();
        return true;
    case PickupKind::Count: break;
    }
    return false;
}

std::optional<std::size_t> Game::pickup_in_sight() const {
    std::optional<std::size_t> best;
    float closest = kNoticed;
    for (std::size_t i = 0; i < pickups_.places().size(); ++i) {
        const Vec3 way = pickups_.places()[i].base + kPickupMiddle - camera().position;
        const float far = std::sqrt(dot(way, way));
        if (!pickups_.there(i) || far >= closest || dot(way, camera().forward()) < far * 0.8f || !sees(pickups_.places()[i].base + kPickupMiddle)) continue;
        closest = far;
        best = i;
    }
    return best;
}

std::optional<Game::Wall> Game::wall_ahead(Vec3 from, Vec3 direction) const {
    std::optional<Wall> found;
    const auto keep = [&](std::optional<float> distance, std::size_t what, bool truck) {
        if (distance && (!found || *distance < found->distance)) found = Wall{*distance, what, truck};
    };
    for (std::size_t i = 0; i < solids_.size(); ++i) keep(solids_[i].hit_by_ray(from, direction), i, false);
    if (mission_) keep(mission_->truck().hit_by_ray(from, direction), 0, true);
    return found;
}

bool Game::strike(const Wall& wall, Vec3 from, Vec3 direction, int damage, std::vector<Hit>& hits) {
    const Vec3 place = from + direction * wall.distance;
    if (wall.truck) {  // no mark: it leaves
        hits.push_back({place, direction * -1.0f, direction, HitKind::Metal, {}});
        return false;
    }
    const Box box = solids_[wall.what];
    hits.push_back(Hit::on(box, place, direction));
    if (!box.glass) wreckage_.hit(level_, box, damage, direction);
    if (!box.glass) {
        if (impacts_.size() == kMaxImpacts) impacts_.erase(impacts_.begin());
        impacts_.push_back(hits.back());
        return false;
    }
    broken_.push_back(box);
    solids_.erase(solids_.begin() + static_cast<std::ptrdiff_t>(wall.what));
    return true;
}

void Game::shoot(Vec3 from, Vec3 direction, const Damage& damage) {
    while (true) {
        const auto wall = wall_ahead(from, direction);
        wreckage_.go_through(level_, from, direction, wall ? wall->distance : kLostBullet, damage.body);
        if (mission_)
            if (auto distance = mission_->shoot(from, direction, wall ? wall->distance : std::numeric_limits<float>::infinity(), damage)) {
                hits_.push_back({from + direction * *distance, direction * -1.0f, direction, HitKind::Hacker, kBlood});
                return;
            }
        if (!wall || !strike(*wall, from, direction, damage.at(wall->distance, false), hits_)) return;
    }
}

void Game::be_shot(Gunshot& shot) {
    const Box body{feet_ - Vec3{kRadius, 0, kRadius}, feet_ + Vec3{kRadius, kHeight, kRadius}, {}};
    const auto me = body.hit_by_ray(shot.from, shot.direction);
    while (true) {
        const auto wall = wall_ahead(shot.from, shot.direction);
        if (me && (!wall || *me < wall->distance)) {
            shot.to = shot.from + shot.direction * *me;
            health_.hurt(static_cast<int>(std::lround(static_cast<float>(shot.damage) * DifficultySpec::of(difficulty_).wounds)), shot.from);
            return;
        }
        shot.to = shot.from + shot.direction * (wall ? wall->distance : kLostBullet);
        wreckage_.go_through(level_, shot.from, shot.direction, wall ? wall->distance : kLostBullet, shot.damage);
        if (!wall || !strike(*wall, shot.from, shot.direction, shot.damage, stray_)) return;
    }
}

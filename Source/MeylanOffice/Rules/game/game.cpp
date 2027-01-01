#include "game/game.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace {

constexpr std::size_t kMaxImpacts = 200;
constexpr Vec3 kBlood{0.30f, 0.004f, 0.006f};
constexpr float kArm = 1.2f;          // metres: to take the axe
constexpr float kNoticed = 5.0f;      // metres: the name of a pickup is written
constexpr Vec3 kPickupMiddle{0, 0.12f, 0};
constexpr float kLostBullet = 60.0f;  // metres: it goes to the sky
constexpr float kShakeFelt = 16.0f; // metres
constexpr float kBlastBreaks = 5.0f;   // metres
constexpr float kBlastPower = 520.0f;  // on what it touches, less and less until there
constexpr float kBeyond = 10.0f;   // how far from where the others walk the players may go
constexpr float kChest = 1.1f;     // of a player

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

namespace {

bool all_down(const std::vector<Player>& players) {
    return std::all_of(players.begin(), players.end(), [](const Player& player) { return player.down(); });
}

}  // namespace

bool Game::won() const { return !all_down(players_) && mission_ && mission_->state() == Mission::State::Won; }

bool Game::lost() const { return all_down(players_) || (mission_ && mission_->state() == Mission::State::Lost); }

void Game::restart() {
    if (mission_) mission_->restart();
    impacts_.clear();
    hits_.clear();
    stray_.clear();
    gunfire_.clear();
    blasts_.clear();
    ride_ = Ride(level_);
    if (!broken_.empty() || wreckage_.count() > 0) solids_ = level_.solids();
    wreckage_.restart(level_);
    broken_.clear();
    pickups_ = Pickups(level_.pickups);
    elapsed_ = 0;
    const std::size_t count = std::max<std::size_t>(players_.size(), 1);
    players_.clear();
    while (players_.size() < count) players_.push_back(newcomer());
}

Player Game::newcomer() const {
    const Vec3 start = level_.player_start;
    const auto at = [&](Vec3 place) { return Player(place, level_.player_yaw, level_.player_drop); };
    if (players_.empty()) return at(start);
    // On the floor, with nobody too close, and no wall between them and the start.
    for (float away : {1.2f, 2.4f, 3.6f})
        for (int side = 0; side < 8; ++side) {
            const float turn = static_cast<float>(side) * std::numbers::pi_v<float> / 4;
            const Vec3 place = start + Vec3{std::cos(turn) * away, 0, std::sin(turn) * away}, chest{0, kChest, 0};
            const bool close = std::any_of(players_.begin(), players_.end(), [&](const Player& other) { return std::hypot(other.feet().x - place.x, other.feet().z - place.z) < 1; });
            const bool floor = std::any_of(solids_.begin(), solids_.end(), [&](const Box& box) { return box.overlaps(place - Vec3{0.1f, 0.3f, 0.1f}, place + Vec3{0.1f, 0, 0.1f}); });
            if (!close && floor && Player::fits(place + Vec3{0, 0.02f, 0}, solids_) && open_between(start + chest, place + chest)) return at(place);
        }
    return at(start);  // no room: they do not stop each other
}

std::size_t Game::join() {
    if (players_.size() == kMostPlayers) throw std::runtime_error("no more players in this game");
    players_.push_back(newcomer());
    return players_.size() - 1;
}

void Game::watch(std::size_t player) {
    if (player >= players_.size()) throw std::runtime_error("nobody has this number");
    me_ = player;
}

bool Game::axe_taken() const {
    return std::any_of(players_.begin(), players_.end(), [](const Player& player) { return player.arsenal().has(WeaponKind::Axe); });
}

void Game::update(const Controls& controls, float dt) {
    std::vector<Controls> all(players_.size());
    all[me_] = controls;
    play(all, dt);
}

void Game::play(const std::vector<Controls>& asked, float dt) {
    hits_.clear();
    stray_.clear();
    gunfire_.clear();
    blasts_.clear();
    wreckage_.forget_news();
    if (std::any_of(asked.begin(), asked.end(), [](const Controls& one) { return one.restart; })) {
        restart();
        return;
    }
    // After a long pause (window dragged...), a big step would go through the walls.
    dt = std::min(dt, 1.0f / 30);
    if (!won() && !lost()) elapsed_ += dt;
    if (won()) ride_.update(dt);
    std::vector<Controls> controls(players_.size());
    for (std::size_t i = 0; i < players_.size(); ++i)  // on the motorbike, they do nothing
        controls[i] = players_[i].able(i < asked.size() && !ride_.on() ? asked[i] : Controls{}, dt);
    if (mission_) {
        Mission::Players seen;  // the ones who can be shot
        for (const Player& player : players_) seen.push_back(player.down() || player.arrival().flying() ? std::nullopt : std::optional(player.feet()));
        mission_->update(dt, seen);
        gunfire_ = mission_->gunshots();
        for (Gunshot& shot : gunfire_) be_shot(shot);
    }
    pickups_.update(mission_ ? mission_->wave() : 0, dt);
    for (std::size_t i = 0; i < players_.size(); ++i) obey(players_[i], controls[i], dt);
    clear_away();
}

void Game::obey(Player& player, const Controls& controls, float dt) {
    player.update(controls, {solids_, mission_ ? &mission_->truck() : nullptr, around_}, elapsed_, dt);
    look_for_axe(player);
    look_for_pickups(player);
    Arsenal& arsenal = player.arsenal();
    if (arsenal.update({controls.shoot, controls.reload, controls.take, controls.next_weapon}, dt)) arsenal.spec().reach > 0 ? strike(player) : shoot(player);
    update_grenades(player, controls.grenade, dt);
}

void Game::update_grenades(Player& player, bool toss, float dt) {
    player.recover(dt);
    Grenades& grenades = player.grenades();
    if (mission_) {
        grenades.start_wave(mission_->wave());
        player.arsenal().start_wave(mission_->wave());
    }
    if (toss && player.arrival().phase() != Arrival::Phase::Aboard && !won() && !lost()) {
        const Camera eyes = player.camera();
        grenades.toss(eyes.position, eyes.forward(), player.speed());
    }
    // They go through the windows, not through the walls.
    for (const Grenades::Grenade& grenade : grenades.flying()) {
        const float far = std::sqrt(dot(grenade.speed, grenade.speed));
        if (far < 4) continue;
        const Vec3 way = grenade.speed * (1 / far);
        const auto wall = wall_ahead(grenade.place, way);
        if (wall && !wall->truck && solids_[wall->what].glass && wall->distance < far * dt + 0.1f) strike(*wall, grenade.place, way, 0, hits_);
    }
    grenades.update(solids_, dt);
    for (const Vec3& place : grenades.blasts()) {
        blasts_.push_back(place);
        blow_up(player, place);
    }
}

bool Game::open_between(Vec3 from, Vec3 to) const {
    const Vec3 way = to - from;
    const float far = std::sqrt(dot(way, way));
    if (far < 0.05f) return true;
    const auto wall = wall_ahead(from, way * (1 / far));
    return !wall || wall->distance > far - 0.05f;
}

void Game::blow_up(const Player& thrower, Vec3 ground) {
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
        mission_->hear_shot(place, number(thrower));
        const std::vector<Hacker> all = mission_->hackers();
        for (const Hacker& hacker : all) {
            if (!hacker.alive()) continue;
            const Vec3 chest = hacker.body.feet() + Vec3{0, (1.2f - hacker.lower()) * hacker.spec().size, 0}, way = chest - place;
            const float far = std::sqrt(dot(way, way));
            const int damage = Grenades::damage(far);
            if (damage == 0 || (!open_between(place, chest) && !open_between(place, hacker.body.feet() + Vec3{0, 0.3f, 0}))) continue;
            mission_->hurt(hacker.number, damage, far < Grenades::kSevers, number(thrower));
            const Vec3 along = far > 0.05f ? way * (1 / far) : Vec3{0, 1, 0};
            hits_.push_back({chest, along * -1.0f, along, HitKind::Hacker, kBlood});
        }
    }
    for (Player& player : players_) {
        const Vec3 chest = player.feet() + Vec3{0, kChest, 0}, way = chest - place;
        const float far = std::sqrt(dot(way, way));
        player.shake(1 - far / kShakeFelt);
        const int damage = Grenades::damage_to_player(far);
        if (damage > 0 && !player.down() && (open_between(place, chest) || open_between(place, player.feet() + Vec3{0, 0.3f, 0}))) player.health().hurt(damage, place);
    }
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

void Game::shoot(Player& player) {
    player.count_shot();
    const Camera eyes = player.camera();
    if (mission_) mission_->hear_shot(eyes.position, number(player));
    const WeaponSpec& weapon = player.arsenal().spec();
    const Vec3 ahead = eyes.forward(), right = eyes.right(), up = eyes.up();
    for (int i = 0; i < weapon.pellets; ++i) {
        const float far = weapon.spread * std::sqrt(dice_.between(0, 1)), turn = dice_.between(0, 2 * std::numbers::pi_v<float>);
        shoot(player, eyes.position, normalize(ahead + right * (far * std::cos(turn)) + up * (far * std::sin(turn))), weapon.damage);
    }
}

// The axe is wide: whoever stands in front of it is hit, a little on the side too.
void Game::strike(Player& player) {
    player.count_shot();
    const Camera eyes = player.camera();
    const WeaponSpec& axe = player.arsenal().spec();
    if (mission_)
        for (float aside : {0.0f, 0.15f, -0.15f, 0.3f, -0.3f, 0.45f, -0.45f}) {
            const Vec3 way = normalize(eyes.forward() + eyes.right() * aside);
            const auto wall = wall_ahead(eyes.position, way);
            const auto distance = mission_->shoot(eyes.position, way, wall ? std::min(wall->distance, axe.reach) : axe.reach, axe.damage, number(player));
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

void Game::look_for_axe(Player& player) {
    if (!level_.axe || axe_taken() || player.down()) return;
    const Vec3 way = level_.axe->base - player.feet();
    if (std::hypot(way.x, way.z) > kArm || std::abs(way.y) > 0.5f) return;
    if (!sees(player, level_.axe->base + Vec3{0, 0.4f, 0})) return;  // on the other side of a wall
    player.find_axe();
}

bool Game::sees(const Player& player, Vec3 place) const {
    const Vec3 eyes = player.camera().position, sight = place - eyes;
    const float far = std::sqrt(dot(sight, sight));
    const auto wall = wall_ahead(eyes, sight * (1 / far));
    return !wall || wall->distance > far;
}

void Game::look_for_pickups(Player& player) {
    if (player.down() || player.arrival().flying()) return;
    for (std::size_t i = 0; i < pickups_.places().size(); ++i) {
        const PickupPlace& item = pickups_.places()[i];
        const Vec3 way = item.base - player.feet();
        // On the floor, on a desk or on a shelf.
        if (!pickups_.there(i) || std::hypot(way.x, way.z) > kArm || way.y < -0.5f || way.y > Player::kEyes || !sees(player, item.base + kPickupMiddle)) continue;
        if (use(player, item.kind)) pickups_.take(i);
    }
}

bool Game::use(Player& player, PickupKind kind) {
    switch (kind) {
    case PickupKind::FirstAid:
        if (player.health().left() >= Health::kFull) return false;
        player.health().heal();
        return true;
    case PickupKind::Vest:
        if (player.health().vest() >= Health::kVest) return false;
        player.health().put_on_vest();
        return true;
    case PickupKind::Ammo:
        if (!player.arsenal().needs_ammo()) return false;
        player.arsenal().find_ammo();
        return true;
    case PickupKind::Grenades:
        if (!player.grenades().needs_more()) return false;
        player.grenades().find();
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
        if (!pickups_.there(i) || far >= closest || dot(way, camera().forward()) < far * 0.8f || !sees(me(), pickups_.places()[i].base + kPickupMiddle)) continue;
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

void Game::shoot(const Player& player, Vec3 from, Vec3 direction, const Damage& damage) {
    while (true) {
        const auto wall = wall_ahead(from, direction);
        wreckage_.go_through(level_, from, direction, wall ? wall->distance : kLostBullet, damage.body);
        if (mission_)
            if (auto distance = mission_->shoot(from, direction, wall ? wall->distance : std::numeric_limits<float>::infinity(), damage, number(player))) {
                hits_.push_back({from + direction * *distance, direction * -1.0f, direction, HitKind::Hacker, kBlood});
                return;
            }
        if (!wall || !strike(*wall, from, direction, damage.at(wall->distance, false), hits_)) return;
    }
}

void Game::be_shot(Gunshot& shot) {
    Player* hit = nullptr;  // the first one on its way
    std::optional<float> far;
    for (Player& player : players_) {
        const auto distance = player.body().hit_by_ray(shot.from, shot.direction);
        if (distance && (!far || *distance < *far)) far = distance, hit = &player;
    }
    while (true) {
        const auto wall = wall_ahead(shot.from, shot.direction);
        if (far && (!wall || *far < wall->distance)) {
            shot.to = shot.from + shot.direction * *far;
            hit->health().hurt(static_cast<int>(std::lround(static_cast<float>(shot.damage) * DifficultySpec::of(difficulty_).wounds)), shot.from);
            return;
        }
        shot.to = shot.from + shot.direction * (wall ? wall->distance : kLostBullet);
        wreckage_.go_through(level_, shot.from, shot.direction, wall ? wall->distance : kLostBullet, shot.damage);
        if (!wall || !strike(*wall, shot.from, shot.direction, shot.damage, stray_)) return;
    }
}

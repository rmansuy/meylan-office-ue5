#include "game/game.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "game/archive.h"
#include "game/nav_grid.h"
#include "game/scatter.h"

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
constexpr float kNeck = 1.45f;     // of a player: above, it is the head
constexpr std::size_t kArena = 40;  // places where the players come back
constexpr float kBetweenPlaces = 5.0f;  // metres
constexpr float kStorey = 3.0f;    // somebody above or below is as far as that many times more
constexpr float kBehind = 0.6f, kShoulder = 1.1f;  // metres: the eyes of Lolo, once carried
constexpr float kArms = 1.3f;      // metres: to lift Lolo
constexpr float kLoaded = 0.5f;    // times their speed, for the player who carries Lolo
constexpr float kAtTruck = 1.6f;   // metres from its doors
constexpr float kSeen = 25.0f;     // metres
constexpr float kAloft = 26.0f, kCircle = 42.0f;  // metres: the way of the helicopter where Roro waits
constexpr float kCircles = 0.12f;  // radians per second
constexpr std::size_t kGoodPlaces = 4;  // one of the best ones, by chance

}  // namespace

Game::Game(Level level, std::uint32_t seed, Mode mode) : level_(std::move(level)), flood_(level_), solids_(level_.solids()), wreckage_(level_), seed_(seed), dice_(mode == Mode::Mission ? 1 : seed) {
    for (const Box& area : level_.walk_areas) {
        if (!around_) around_ = area;
        for (int axis = 0; axis < 3; ++axis) {
            around_->min[axis] = std::min(around_->min[axis], area.min[axis] - kBeyond);
            around_->max[axis] = std::max(around_->max[axis], area.max[axis] + kBeyond);
        }
    }
    set_mode(mode);
}

void Game::set_mode(Mode mode) {
    mode_ = mode;
    mission_.reset();
    match_.reset();
    hunt_.reset();
    if (mode == Mode::Deathmatch) {
        match_.emplace();
        if (arena_.empty()) arena_ = arena();
    } else if (level_.lolo) {
        mission_.emplace(level_, seed_, mode == Mode::Hunt || mode == Mode::Rescue ? Mission::Kind::Hunt : Mission::Kind::Waves);
        if (mode == Mode::Hunt || mode == Mode::Rescue) hunt_.emplace(mode == Mode::Rescue);
        mission_->set_difficulty(difficulty_);
    }
    restart();
}

std::vector<Vec3> Game::arena() const {
    const NavGrid grid(solids_, level_.lolo.value_or(level_.player_start), level_.walk_areas);
    std::vector<Vec3> places;
    for (int point : Scatter::points(grid, level_.boxes, -1000, kArena, kBetweenPlaces))
        if (const Vec3 place = grid.position(point) + Vec3{0, 0.02f, 0}; Player::fits(place, solids_)) places.push_back(place);
    if (places.empty()) places.push_back(level_.player_start);
    return places;
}

void Game::set_difficulty(Difficulty difficulty) {
    difficulty_ = difficulty;
    if (mission_) mission_->set_difficulty(difficulty);
}

namespace {

constexpr float kAhead = 0.3f;  // seconds: no more, a copy waits for the host

bool same(Vec3 a, Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

bool all_down(const std::vector<Player>& players) {
    return std::all_of(players.begin(), players.end(), [](const Player& player) { return player.down(); });
}

}  // namespace

bool Game::won() const { return !versus() && !all_down(players_) && mission_ && mission_->state() == Mission::State::Won; }

bool Game::empty() const {
    return std::all_of(players_.begin(), players_.end(), [](const Player& player) { return player.gone(); });
}

int Game::alive() const {
    if (!mission_) return 0;
    const auto& all = mission_->hackers();
    return static_cast<int>(std::count_if(all.begin(), all.end(), [](const Hacker& one) { return one.alive(); }));
}

Game::Tally Game::tally(std::size_t player) const {
    if (match_) return {match_->score(static_cast<int>(player)).kills, match_->score(static_cast<int>(player)).falls};
    return player < tallies_.size() ? tallies_[player] : Tally{};
}

bool Game::lost() const { return !versus() && !empty() && (all_down(players_) || (mission_ && mission_->state() == Mission::State::Lost)); }

void Game::restart() {
    ++story_;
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
    panes_.clear();
    glides_.clear();
    pickups_ = Pickups(level_.pickups);
    if (hunt_) hunt_->next_round();
    if (match_) match_.emplace();
    if (versus()) {
        std::vector<PickupPlace> items = level_.pickups;
        items.insert(items.end(), level_.weapons.begin(), level_.weapons.end());
        if (level_.axe) items.push_back({PickupKind::Axe, level_.axe->base, level_.axe->yaw});  // the last one
        pickups_ = Pickups(items, Pickups::Clock::Seconds);
    }
    trails_.clear();
    tallies_.assign(kMostPlayers, {});
    elapsed_ = 0;
    const std::size_t count = std::max<std::size_t>(players_.size(), 1);
    std::vector<bool> gone;
    for (const Player& player : players_) gone.push_back(player.gone());
    players_.clear();
    while (players_.size() < count) {
        players_.push_back(newcomer());
        if (players_.size() <= gone.size() && gone[players_.size() - 1]) players_.back().leave();
        else if (match_) match_->join(static_cast<int>(players_.size()) - 1);
    }
    if (!hunt_) return;
    // Who is Lolo is only known now that they are all there.
    for (std::size_t i = 0; i < players_.size(); ++i)
        if (!players_[i].gone() && !hunt_->here(static_cast<int>(i))) hunt_->join(static_cast<int>(i));
    for (std::size_t i = 0; i < players_.size(); ++i)
        if (!players_[i].gone()) players_[i] = hunt_->is_lolo(static_cast<int>(i)) ? lolo_played() : hunter();
    if (hunt_->roro() != Hunt::kNobody) wait_aloft(players_[static_cast<std::size_t>(hunt_->roro())], 0);
}

Player Game::jumper() {
    Player player = starter();
    player.start_with_pistol();
    return player;
}

// The helicopter goes around the building, and they look at it.
void Game::wait_aloft(Player& roro, float dt) {
    const Box all = level_.walk_areas.empty() ? Box{level_.player_start, level_.player_start, {}} : level_.walk_areas.front();
    const float turn = elapsed_ * kCircles, yaw = roro.aloft() ? roro.yaw() + dt * kCircles : turn - std::numbers::pi_v<float> / 2;
    const Vec3 middle = (all.min + all.max) * 0.5f;
    if (!roro.aloft()) roro = jumper();
    roro.wait_aloft({middle.x + std::cos(turn) * kCircle, level_.player_start.y + kAloft, middle.z + std::sin(turn) * kCircle}, yaw);
}

Player Game::fighter() {
    std::vector<std::pair<float, Vec3>> places;  // how far the closest of the others is
    for (const Vec3& place : arena_) {
        float closest = 1000;
        for (const Player& other : players_) {
            if (other.down()) continue;
            const Vec3 way = other.feet() - place;
            closest = std::min(closest, std::sqrt(dot(way, way)) + std::abs(way.y) * (kStorey - 1));
        }
        places.emplace_back(closest, place);
    }
    std::stable_sort(places.begin(), places.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    const Vec3 place = places[dice_.below(players_.empty() ? places.size() : std::min(places.size(), kGoodPlaces))].second;
    // They look where there is the most room.
    float yaw = 0, farthest = -1;
    for (int side = 0; side < 8; ++side) {
        const float turn = static_cast<float>(side) * std::numbers::pi_v<float> / 4;
        const auto wall = wall_ahead(place + Vec3{0, kChest, 0}, Camera{{}, turn, 0}.forward());
        if (const float far = wall ? wall->distance : kLostBullet; far > farthest) farthest = far, yaw = turn;
    }
    Player player(place, yaw, 0);
    player.start_with_pistol();
    return player;
}

Player Game::lolo_played() {
    Player player(*level_.lolo + Vec3{0, 0.02f, 0}, level_.lolo_yaw, 0);
    player.arsenal().find(WeaponKind::Axe);
    player.arsenal().take_at_once(WeaponKind::Pistol);
    return player;
}

Player Game::hunter() {
    const Vec3 doors = mission_->truck().way_in(), out = normalize(doors - mission_->truck().place());
    const float yaw = std::atan2(out.x, -out.z);
    const auto at = [&](Vec3 place) {
        Player player(place + Vec3{0, 0.02f, 0}, yaw, 0);
        player.start_with_pistol();
        return player;
    };
    for (float away : {1.0f, 2.2f, 3.4f, 4.6f})
        for (float aside : {0.0f, 1.2f, -1.2f, 2.4f, -2.4f}) {
            const Vec3 place = mission_->standing_room(doors + out * away + Vec3{-out.z, 0, out.x} * aside);
            const bool close = std::any_of(players_.begin(), players_.end(), [&](const Player& other) { return !other.gone() && std::hypot(other.feet().x - place.x, other.feet().z - place.z) < 0.9f; });
            if (!close && Player::fits(place + Vec3{0, 0.02f, 0}, solids_)) return at(place);
        }
    return at(mission_->standing_room(doors));  // no room: they do not stop each other
}

Player Game::newcomer() {
    if (match_) return fighter();
    if (hunt_ && hunt_->lolo() != Hunt::kNobody) return hunter();
    return starter();
}

Player Game::starter() const {
    const Vec3 start = level_.player_start;
    const auto at = [&](Vec3 place) { return Player(place, level_.player_yaw, level_.player_drop); };
    if (players_.empty()) return at(start);
    // On the floor, with nobody too close, and no wall between them and the start.
    for (float away : {1.2f, 2.4f, 3.6f})
        for (int side = 0; side < 8; ++side) {
            const float turn = static_cast<float>(side) * std::numbers::pi_v<float> / 4;
            const Vec3 place = start + Vec3{std::cos(turn) * away, 0, std::sin(turn) * away}, chest{0, kChest, 0};
            const bool close = std::any_of(players_.begin(), players_.end(), [&](const Player& other) { return !other.gone() && std::hypot(other.feet().x - place.x, other.feet().z - place.z) < 1; });
            const bool floor = std::any_of(solids_.begin(), solids_.end(), [&](const Box& box) { return box.overlaps(place - Vec3{0.1f, 0.3f, 0.1f}, place + Vec3{0.1f, 0, 0.1f}); });
            if (!close && floor && Player::fits(place + Vec3{0, 0.02f, 0}, solids_) && open_between(start + chest, place + chest)) return at(place);
        }
    return at(start);  // no room: they do not stop each other
}

std::size_t Game::join() {
    const bool first = empty();
    std::size_t number = watches_ ? 1 : 0;
    while (number < players_.size() && !players_[number].gone()) ++number;
    if (number == kMostPlayers) throw std::runtime_error("no more players in this game");
    if (number == players_.size()) players_.push_back(newcomer());
    else players_[number] = newcomer();
    if (number < trails_.size()) trails_[number].forget();
    tallies_[number] = {};
    if (hunt_) {
        hunt_->join(static_cast<int>(number));
        if (hunt_->is_lolo(static_cast<int>(number))) players_[number] = lolo_played();
        if (hunt_->is_roro(static_cast<int>(number))) wait_aloft(players_[number], 0);
    }
    if (match_) match_->join(static_cast<int>(number));
    if (first) restart();  // it waited for them
    if (!match_) return number;
    // Who waited alone may have found all the weapons: everyone starts with the same.
    if (!match_->waiting() && match_->left() == Deathmatch::kLasts) restart();
    return number;
}

void Game::only_watch() {
    watches_ = true;
    leave(0);
}

void Game::leave(std::size_t player) {
    if (player >= players_.size()) return;
    players_[player].leave();
    if (match_) match_->leave(static_cast<int>(player));
    if (!hunt_) return;
    const bool lolo = hunt_->is_lolo(static_cast<int>(player));
    hunt_->leave(static_cast<int>(player));
    if (lolo) restart();  // somebody else is
}

void Game::watch(std::size_t player) {
    if (player >= players_.size()) throw std::runtime_error("nobody has this number");
    me_ = player;
}

bool Game::axe_taken() const {
    return std::any_of(players_.begin(), players_.end(), [](const Player& player) { return player.arsenal().has(WeaponKind::Axe); });
}

bool Game::axe_waits() const {
    return level_.axe && (versus() ? pickups_.there(pickups_.places().size() - 1) : !axe_taken());
}

void Game::update(const Controls& controls, float dt) {
    std::vector<Controls> all(players_.size());
    all[me_] = controls;
    play(all, dt);
}

void Game::play(const std::vector<Controls>& asked, float dt) {
    std::vector<std::vector<Command>> all(players_.size(), {Command{{}, dt}});
    for (std::size_t i = 0; i < std::min(asked.size(), all.size()); ++i) all[i][0].controls = asked[i];
    play(all, dt);
}

void Game::play(const std::vector<std::vector<Command>>& asked, float dt) {
    hits_.clear();
    stray_.clear();
    gunfire_.clear();
    blasts_.clear();
    wreckage_.forget_news();
    if (std::any_of(asked.begin(), asked.end(), [](const auto& all) { return std::any_of(all.begin(), all.end(), [](const Command& one) { return one.controls.restart; }); })) {
        restart();
        return;
    }
    if (empty()) return;
    // After a long pause (window dragged...), a big step would go through the walls.
    dt = std::min(dt, Command::kLongest);
    if (!won() && !lost()) elapsed_ += dt;
    if (won()) ride_.update(dt);
    std::vector<bool> stood;
    for (const Player& player : players_) stood.push_back(!player.down());
    std::vector<std::vector<Command>> commands(players_.size());
    for (std::size_t i = 0; i < std::min(asked.size(), players_.size()); ++i)
        for (const Command& one : asked[i]) {
            const float seconds = std::min(one.seconds, Command::kLongest);
            if (hunt_ && hunt_->is_lolo(static_cast<int>(i))) hunt_->struggle(one.controls.shoot, lolo_carried(), seconds);
            commands[i].push_back({allowed(players_[i], {one.controls, seconds}), seconds, one.seen});
        }
    if (hunt_) tell_mission();
    if (mission_) {
        Mission::Players seen;  // the ones who can be shot
        for (const Player& player : players_) seen.push_back(player.down() || player.arrival().flying() || (hunt_ && !hunt_->with_lolo(number(player))) ? std::nullopt : std::optional(player.feet()));
        const int wave = mission_->wave();
        mission_->update(dt, seen);
        if (wave > 0 && mission_->wave() > wave)  // who was down comes back with the next truck, when they are several
            for (Player& player : players_)
                if (player.down() && !player.gone() && !lost()) player = newcomer();
        gunfire_ = mission_->gunshots();
        for (Gunshot& shot : gunfire_) be_shot(shot);
    }
    if (match_) match_->update(dt);
    if (hunt_) hunt_->update(dt);
    if (hunt_ && hunt_->roro_waits() && !hunt_->over()) wait_aloft(players_[static_cast<std::size_t>(hunt_->roro())], dt);
    if (versus()) {
        trails_.resize(players_.size());
        for (std::size_t i = 0; i < players_.size(); ++i) {
            const int who = static_cast<int>(i);
            if (match_ ? !match_->must_come_back(who) : !hunt_->must_come_back(who)) continue;
            players_[i] = hunt_ && hunt_->is_roro(who) ? jumper() : newcomer();
            match_ ? match_->come_back(who) : hunt_->come_back(who);
            trails_[i].forget();
            commands[i].clear();  // what they asked for while they were on the floor
        }
    }
    pickups_.update(versus() ? static_cast<int>(elapsed_) : mission_ ? mission_->wave() : 0, dt);
    for (std::size_t i = 0; i < players_.size(); ++i)
        for (const Command& one : commands[i]) obey(players_[i], one);
    if (hunt_ && !hunt_->over()) carry_lolo(dt);
    for (std::size_t i = 0; i < trails_.size(); ++i)
        if (!players_[i].gone()) trails_[i].remember(elapsed_, players_[i].feet());
    for (std::size_t i = 0; i < players_.size(); ++i)
        if (stood[i] && players_[i].down() && !players_[i].gone()) ++tallies_[i].falls;
    clear_away();
}

// On the motorbike, they do nothing; when a deathmatch or a hunt is over, they only look.
// The one who carries Lolo has no hand left.
Controls Game::allowed(Player& player, const Command& command) {
    Controls asked = ride_.on() ? Controls{} : command.controls;
    const int who = number(player);
    if (hunt_ && hunt_->carrier() == who) {
        asked.strafe *= kLoaded;
        asked.advance *= kLoaded;
        asked.run = asked.jump = asked.shoot = asked.grenade = asked.reload = false;
    }
    if ((versus() && over()) || (hunt_ && hunt_->is_stunned(who))) {
        asked = {};
        asked.turn = command.controls.turn;
        asked.look_up = command.controls.look_up;
    }
    return player.able(asked, command.seconds);
}

void Game::obey(Player& player, const Command& command) {
    if (player.gone()) return;
    const Controls& controls = command.controls;
    const float dt = command.seconds;
    seen_ = command.seen;
    player.update(controls, room(), elapsed_, dt);
    look_for_axe(player);
    look_for_pickups(player);
    Arsenal& arsenal = player.arsenal();
    if (arsenal.update({controls.shoot, controls.reload, controls.take, controls.next_weapon}, dt)) arsenal.spec().reach > 0 ? strike(player) : shoot(player);
    update_grenades(player, controls.grenade, dt);
}

void Game::tell_mission() {
    if (hunt_->lolo() == Hunt::kNobody) return mission_->follow({mission_->lolo().body().feet()}, 0);
    const Player& lolo = players_[static_cast<std::size_t>(hunt_->lolo())];
    const int carrier = hunt_->carrier();
    const Player& there = carrier == Hunt::kNobody ? lolo : players_[static_cast<std::size_t>(carrier)];
    mission_->follow({there.feet(), there.yaw(), hunt_->lolo_down(), carrier != Hunt::kNobody}, hunt_->hackers_to_add());
    report_lolo();
}

void Game::report_lolo() {
    const Vec3 chest = mission_->lolo().chest();
    for (const Player& player : players_) {
        if (player.down() || hunt_->with_lolo(number(player))) continue;
        const Vec3 way = chest - player.camera().position;
        const float far = std::sqrt(dot(way, way));
        if (far < kSeen && dot(way, player.camera().forward()) > far * 0.7f && sees(player, chest)) return mission_->report();
    }
}

void Game::carry_lolo(float dt) {
    if (hunt_->lolo() == Hunt::kNobody) return;
    Player& lolo = players_[static_cast<std::size_t>(hunt_->lolo())];
    if (mission_->state() == Mission::State::Lost) return hunt_->end(Hunt::End::Taken);
    if (!hunt_->lolo_down()) return;
    if (!mission_->kidnapper())
        for (const Player& player : players_) {
            const Vec3 way = lolo.feet() - player.feet();
            if (!player.down() && std::hypot(way.x, way.z) < kArms && std::abs(way.y) < 1) hunt_->grab(number(player), dt);
        }
    // Where the one who carries Lolo is, and where they look.
    std::optional<std::pair<Vec3, float>> under;
    if (const Hacker* kidnapper = mission_->kidnapper()) under = {kidnapper->body.feet(), kidnapper->body.yaw()};
    else if (hunt_->carrier() != Hunt::kNobody) {
        const Player& carrier = players_[static_cast<std::size_t>(hunt_->carrier())];
        under = {carrier.feet(), carrier.yaw()};
    }
    if (!under && hunt_->roro() != Hunt::kNobody) {
        const Player& roro = players_[static_cast<std::size_t>(hunt_->roro())];
        const Vec3 way = lolo.feet() - roro.feet();
        if (!roro.down() && std::hypot(way.x, way.z) < kArms && std::abs(way.y) < 1) hunt_->help(dt);
    }
    if (hunt_->freed() >= 1) {
        mission_->release_lolo();
        hunt_->rise();
        return lolo.rise(mission_->standing_room(under ? under->first : lolo.feet()) + Vec3{0, 0.02f, 0}, Hunt::kRisesWith);
    }
    if (!under) {
        if (lolo.held()) lolo.hold(mission_->standing_room(lolo.feet() - Vec3{0, kShoulder, 0}) + Vec3{0, 0.02f, 0}), lolo.let_go();
        return;
    }
    lolo.hold(under->first + Vec3{-std::sin(under->second) * kBehind, kShoulder, std::cos(under->second) * kBehind});
    const Vec3 left = mission_->truck().way_in() - under->first;
    if (hunt_->carrier() == Hunt::kNobody || std::hypot(left.x, left.z) > kAtTruck || std::abs(left.y) > 1.5f) return;
    mission_->take_away();
    hunt_->end(Hunt::End::Taken);
}

void Game::handle_grenades(Player& player, bool toss, float dt) {
    player.recover(dt);
    if (toss && player.arrival().phase() != Arrival::Phase::Aboard && !player.down() && !won() && !lost()) {
        const Camera eyes = player.camera();
        player.grenades().toss(eyes.position, eyes.forward(), player.speed());
    }
}

void Game::update_grenades(Player& player, bool toss, float dt) {
    Grenades& grenades = player.grenades();
    if (mission_ && !hunt_) {
        grenades.start_wave(mission_->wave());
        player.arsenal().start_wave(mission_->wave());
    }
    handle_grenades(player, toss, dt);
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
    if (mission_ && (!hunt_ || hunt_->with_lolo(number(thrower)))) {
        mission_->hear_shot(place, number(thrower));
        const std::vector<Hacker> all = mission_->hackers();
        const int before = alive();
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
        tallies_[static_cast<std::size_t>(number(thrower))].kills += before - alive();
    }
    for (Player& player : players_) {
        if (player.gone() || player.aloft()) continue;
        const Vec3 chest = player.feet() + Vec3{0, kChest, 0}, way = chest - place;
        const float far = std::sqrt(dot(way, way));
        player.shake(1 - far / kShakeFelt);
        const int damage = Grenades::damage_to_player(far);
        if (damage > 0 && !player.down() && (open_between(place, chest) || open_between(place, player.feet() + Vec3{0, 0.3f, 0}))) wound(player, damage, place, thrower, WeaponKind::Count);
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

Box Game::body_seen(std::size_t player) const {
    Box body = players_[player].body();
    if (player >= trails_.size() || seen_ < 0) return body;
    const Vec3 feet = players_[player].feet(), aside = trails_[player].at(seen_, feet) - feet;
    body.min = body.min + aside;
    body.max = body.max + aside;
    return body;
}

std::optional<float> Game::hit_somebody(const Player& player, Vec3 from, Vec3 direction, float max_distance, const Damage& damage) {
    Player* hit = nullptr;  // the first one on its way
    float far = max_distance, feet = 0;
    for (std::size_t i = 0; i < players_.size(); ++i) {
        if (players_[i].down() || !enemies(number(player), static_cast<int>(i))) continue;
        const Box body = body_seen(i);
        if (const auto distance = body.hit_by_ray(from, direction); distance && *distance < far) far = *distance, hit = &players_[i], feet = body.min.y;
    }
    const int before = alive();
    if (mission_ && (!hunt_ || hunt_->with_lolo(number(player))))
        if (const auto distance = mission_->shoot(from, direction, far, damage, number(player))) {
            tallies_[static_cast<std::size_t>(number(player))].kills += before - alive();
            hits_.push_back({from + direction * *distance, direction * -1.0f, direction, HitKind::Hacker, kBlood});
            return distance;
        }
    if (!hit) return std::nullopt;
    const Vec3 place = from + direction * far;
    wound(*hit, Deathmatch::damage(damage.at(far, place.y > feet + kNeck)), from, player, player.arsenal().kind());
    hits_.push_back({place, direction * -1.0f, direction, HitKind::Hacker, kBlood});
    return far;
}

void Game::wound(Player& victim, int damage, Vec3 from, const Player& by, WeaponKind weapon) {
    if (match_ && (match_->over() || match_->is_protected(number(victim)))) return;
    if (hunt_) {
        const int who = number(victim), from_whom = number(by);
        if (victim.arrival().flying()) return;  // Roro has both hands on the parachute
        if (hunt_->over() || hunt_->is_protected(who) || (who != from_whom && !hunt_->enemies(who, from_whom))) return;
        if (hunt_->is_lolo(who)) damage = Hunt::damage_to_lolo(damage);
    }
    const bool before = victim.down();
    victim.health().hurt(damage, from);
    if (match_ && !before && victim.down()) match_->fall(number(victim), number(by), weapon);
    if (hunt_ && !before && victim.down()) hunt_->fall(number(victim));
    if (!before && victim.down() && &victim != &by) ++tallies_[static_cast<std::size_t>(number(by))].kills;
}

std::optional<std::size_t> Game::rival_in_sight() const {
    if (!match_ || me().down()) return std::nullopt;
    const Camera eyes = camera();
    const auto wall = wall_ahead(eyes.position, eyes.forward());
    float far = wall ? wall->distance : kLostBullet;
    std::optional<std::size_t> found;
    for (std::size_t i = 0; i < players_.size(); ++i)
        if (i != me_ && !players_[i].down())
            if (const auto distance = players_[i].body().hit_by_ray(eyes.position, eyes.forward()); distance && *distance < far) far = *distance, found = i;
    return found;
}

void Game::shoot(Player& player) {
    player.count_shot();
    if (match_) match_->attack(number(player));
    if (hunt_) hunt_->attack(number(player));
    const Camera eyes = player.camera();
    if (mission_ && (!hunt_ || hunt_->with_lolo(number(player)))) mission_->hear_shot(eyes.position, number(player));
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
    if (match_) match_->attack(number(player));
    if (hunt_) hunt_->attack(number(player));
    const Camera eyes = player.camera();
    const WeaponSpec& axe = player.arsenal().spec();
    if (mission_ || match_)
        for (float aside : {0.0f, 0.15f, -0.15f, 0.3f, -0.3f, 0.45f, -0.45f}) {
            const Vec3 way = normalize(eyes.forward() + eyes.right() * aside);
            const auto wall = wall_ahead(eyes.position, way);
            const float reach = wall ? std::min(wall->distance, axe.reach) : axe.reach;
            if (hit_somebody(player, eyes.position, way, reach, axe.damage)) return;
        }
    const auto wall = wall_ahead(eyes.position, eyes.forward());
    if (!wall || wall->distance > axe.reach) return;
    const std::vector<Hit> marks = impacts_;
    strike(*wall, eyes.position, eyes.forward(), axe.damage.body, hits_);
    impacts_ = marks;  // the ones of bullets
}

void Game::look_for_axe(Player& player) {
    if (!level_.axe || versus() || axe_taken() || player.down()) return;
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
        if (use(player, item.kind)) pickups_.take(i, number(player));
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
    case PickupKind::Shotgun:
    case PickupKind::MachineGun:
    case PickupKind::Axe: {
        const WeaponKind weapon = kind == PickupKind::Shotgun ? WeaponKind::Shotgun : kind == PickupKind::Axe ? WeaponKind::Axe : WeaponKind::MachineGun;
        if (player.arsenal().has(weapon) && (weapon == WeaponKind::Axe || player.arsenal().spare(weapon) >= Arsenal::ammo(weapon).most)) return false;
        player.arsenal().find(weapon);
        return true;
    }
    case PickupKind::Count: break;
    }
    return false;
}

std::optional<PickupKind> Game::just_taken() const {
    return pickups_.taken_by() == static_cast<int>(me_) ? pickups_.news() : std::nullopt;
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
    for (std::size_t i = 0; i < level_.boxes.size(); ++i)
        if (same(level_.boxes[i].min, box.min) && same(level_.boxes[i].max, box.max)) panes_.push_back(static_cast<std::uint16_t>(i));
    solids_.erase(solids_.begin() + static_cast<std::ptrdiff_t>(wall.what));
    return true;
}

void Game::shoot(const Player& player, Vec3 from, Vec3 direction, const Damage& damage) {
    while (true) {
        const auto wall = wall_ahead(from, direction);
        wreckage_.go_through(level_, from, direction, wall ? wall->distance : kLostBullet, damage.body);
        if (hit_somebody(player, from, direction, wall ? wall->distance : std::numeric_limits<float>::infinity(), damage)) return;
        if (!wall || !strike(*wall, from, direction, damage.at(wall->distance, false), hits_)) return;
    }
}

void Game::be_shot(Gunshot& shot) {
    Player* hit = nullptr;  // the first one on its way
    std::optional<float> far;
    for (Player& player : players_) {
        if (player.gone() || player.aloft() || (hunt_ && !hunt_->with_lolo(number(player)))) continue;
        const auto distance = player.body().hit_by_ray(shot.from, shot.direction);
        if (distance && (!far || *distance < *far)) far = distance, hit = &player;
    }
    while (true) {
        const auto wall = wall_ahead(shot.from, shot.direction);
        if (far && (!wall || *far < wall->distance)) {
            shot.to = shot.from + shot.direction * *far;
            int damage = static_cast<int>(std::lround(static_cast<float>(shot.damage) * DifficultySpec::of(difficulty_).wounds));
            if (hunt_ && (hunt_->over() || hit->arrival().flying() || hunt_->is_protected(number(*hit)))) return;
            if (hunt_ && hunt_->is_lolo(number(*hit))) damage = Hunt::damage_to_lolo(damage);
            const bool before = hit->down();
            hit->health().hurt(damage, shot.from);
            if (hunt_ && !before && hit->down()) hunt_->fall(number(*hit));
            return;
        }
        shot.to = shot.from + shot.direction * (wall ? wall->distance : kLostBullet);
        wreckage_.go_through(level_, shot.from, shot.direction, wall ? wall->distance : kLostBullet, shot.damage);
        if (!wall || !strike(*wall, shot.from, shot.direction, shot.damage, stray_)) return;
    }
}

Events Game::events() const { return {hits_, stray_, gunfire_, blasts_, mission_ && mission_->lolo().punch() == 1}; }

void Game::sync(Archive& data) {
    float elapsed = elapsed_;
    data.sync(elapsed);
    elapsed_ = std::max(elapsed_, elapsed);  // a copy may be a little ahead: it never goes back
    told_ = elapsed;
    data.sync_choice(difficulty_, Difficulty::Count);

    const std::size_t count = data.sync_count(players_.size(), kMostPlayers);
    if (count == 0) throw std::runtime_error("a packet has no player");
    while (players_.size() < count) players_.push_back(newcomer());
    while (players_.size() > count) players_.pop_back();
    for (Player& player : players_) player.sync(data);

    if (mission_) mission_->sync(data);
    if (match_) match_->sync(data);
    if (hunt_) hunt_->sync(data);
    if (hunt_ && hunt_->lolo() >= static_cast<int>(players_.size())) throw std::runtime_error("a packet has no Lolo");
    pickups_.sync(data);
    wreckage_.sync(data);
    std::vector<std::uint16_t> panes = panes_;
    panes.resize(data.sync_count(panes.size(), level_.boxes.size()));
    for (std::uint16_t& pane : panes) {
        data.sync(pane);
        if (pane >= level_.boxes.size() || !level_.boxes[pane].glass) throw std::runtime_error("a packet breaks a window that is not there");
        if (std::find(panes_.begin(), panes_.end(), pane) != panes_.end()) continue;
        const Box box = level_.boxes[pane];
        panes_.push_back(pane);
        broken_.push_back(box);
        std::erase_if(solids_, [&](const Box& solid) { return same(solid.min, box.min) && same(solid.max, box.max); });
    }
}

void Game::begin_copy(float dt) {
    hits_.clear();
    stray_.clear();
    gunfire_.clear();
    blasts_.clear();
    wreckage_.forget_news();
    if (!won() && !lost()) elapsed_ = std::max(elapsed_, std::min(elapsed_ + dt, told_ + kAhead));
    if (won()) ride_.update(dt);
    pickups_.fade(dt);
    if (mission_) mission_->fade(dt);
    if (match_) match_->update(dt);
    if (hunt_ && hunt_->left() > dt) hunt_->update(dt);  // the host says how it ends
}

void Game::copy_again(std::uint32_t story, Mode mode) {
    if (mode == mode_) restart();
    else set_mode(mode);
    story_ = story;
    told_ = 0;
}

void Game::copy(Archive& data, std::size_t player) {
    const std::vector<Player> before = players_;
    sync(data);
    watch(player);
    glides_.clear();
    for (std::size_t i = 0; i < players_.size(); ++i) {
        const Player& now = players_[i];
        const Player& from = i < before.size() ? before[i] : now;
        glides_.emplace_back(from.feet(), from.yaw(), now.feet(), now.yaw());
    }
    clear_away();
}

void Game::show(const Events& events) {
    hits_ = events.hits;
    stray_ = events.stray;
    gunfire_ = events.gunfire;
    blasts_ = events.blasts;
    for (const std::vector<Hit>* all : {&hits_, &stray_})
        for (const Hit& hit : *all) {
            const bool truck = hit.kind == HitKind::Metal && dot(hit.color, hit.color) == 0;
            if (hit.kind == HitKind::Glass || hit.kind == HitKind::Hacker || truck) continue;
            if (impacts_.size() == kMaxImpacts) impacts_.erase(impacts_.begin());
            impacts_.push_back(hit);
        }
    if (mission_) mission_->show(gunfire_, events.punched);
}

void Game::predict(const Command& command) {
    Player& player = players_[me_];
    const Controls controls = allowed(player, command);
    player.update(controls, room(), elapsed_, command.seconds);
    Arsenal& arsenal = player.arsenal();
    if (arsenal.update({controls.shoot, controls.reload, controls.take, controls.next_weapon}, command.seconds)) player.count_shot();
    handle_grenades(player, controls.grenade, command.seconds);
    player.grenades().update(solids_, command.seconds);
}

void Game::glide(float part) {
    for (std::size_t i = 0; i < std::min(glides_.size(), players_.size()); ++i)
        if ((i != me_ || players_[i].held()) && !players_[i].gone()) players_[i].put(glides_[i].place(part), i == me_ ? players_[i].yaw() : glides_[i].yaw(part));
    if (mission_) mission_->glide(part);
}

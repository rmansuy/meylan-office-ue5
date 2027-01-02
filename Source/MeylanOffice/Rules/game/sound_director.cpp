#include "game/sound_director.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace {

constexpr float kPlayerStride = 1.9f;  // metres between two steps
constexpr float kHackerStride = 0.7f;  // as their legs move
constexpr float kStepsHeard = 14.0f;   // metres
constexpr float kMouth = 1.2f;         // above the feet
constexpr float kBeforeFirstLine = 1.5f;
constexpr float kBetweenLines = 5.0f;
constexpr float kBetweenCries = 1.5f;  // once kidnapped
constexpr float kBetweenRotors = 1.2f;   // half of what each one lasts: they fade into each other
constexpr float kBetweenEngines = 0.35f;
constexpr float kBetweenGushes = 0.6f;
constexpr float kWaterHeard = 9.0f;    // metres
constexpr float kNoises = 0.6f;        // volume of all that is not a voice
constexpr float kUnderVoice = 0.12f;   // and while somebody talks
constexpr float kShotUnderVoice = 0.3f;  // the player must still feel the pistol
constexpr float kPainUnderVoice = 0.6f;  // a scream goes through everything
constexpr float kScream = 0.9f;        // seconds
constexpr float kCaseFalls = 0.6f;     // seconds after the shot
constexpr float kShellFalls = 1.0f;
constexpr float kLastMinute = 60.0f;   // of a deathmatch
constexpr float kClose = 12.0f;        // Lolo sees the hackers and stands up to them

const char* sound_of(PickupKind kind) {
    switch (kind) {
    case PickupKind::Ammo: return "reload_pistol";
    case PickupKind::Shotgun: return "pump";
    case PickupKind::MachineGun: return "reload_machine_gun";
    case PickupKind::Grenades: return "bounce";
    case PickupKind::Vest: return "parachute";  // cloth
    default: return "take";
    }
}

}  // namespace

bool SoundCue::signal() const { return name == "alarm" || name == "danger" || name == "won" || name == "lost" || name == "ride"; }

Vec3 SoundDirector::mouth(const Hacker& hacker) { return hacker.body.feet() + Vec3{0, 1.6f * hacker.spec().size, 0}; }

Vec3 SoundDirector::mouth(const Mission& mission) { return mission.lolo().body().feet() + Vec3{0, kMouth, 0}; }

std::vector<SoundCue> SoundDirector::listen(const Game& game, float dt, bool talking) {
    std::vector<SoundCue> cues;
    const int me = static_cast<int>(&game.me() - game.players().data());
    if (std::exchange(me_, me) != me) {  // who only watches looks at another player: nothing happened to them
        remember(game);
        others_.clear();
    }
    if (!started_ || game.elapsed() < elapsed_) {  // a new game
        remember(game);
        started_ = true;
        stride_ = 0;
        silence_ = kBeforeFirstLine;
        rotor_ = engine_ = case_ = water_ = 0;
        wet_ = false;
        crying_.clear();
        others_.clear();
        return cues;
    }
    if (game.shots() > shots_) hear_shot(game, cues);
    hear_cases(game, dt, cues);
    hear_weapon(game.arsenal(), cues);
    hear_gunfire(game, cues);
    hear_grenades(game, cues);
    hear_wreckage(game, cues);
    hear_pain(game, dt, cues);
    hear_others(game, dt, cues);
    if (game.match()) hear_match(*game.match(), me, cues);
    if (game.hunt()) hear_hunt(game, dt, cues);
    hear_steps(game, cues);
    if (!game.ride().on()) hear_vehicles(game, dt, cues);
    if (game.ride().begins()) cues.push_back({"ride", {}, 1});
    if (game.arsenal().has(WeaponKind::Axe) && !has_axe_) cues.push_back({"hero_axe", {}, 1, false, true});
    if (game.mission() && !game.hunt()) {
        // One voice at a time: Lolo lets the player jump first.
        const Arrival::Phase phase = game.arrival().phase();
        const bool jumping = phase == Arrival::Phase::Aboard || phase == Arrival::Phase::Falling;
        if (!game.health().down()) hear_mission(*game.mission(), dt, talking || jumping || (game.arsenal().has(WeaponKind::Axe) && !has_axe_), cues);
    }
    hear_water(game, dt, talking, cues);
    const bool voice = talking || std::any_of(cues.begin(), cues.end(), [](const SoundCue& cue) { return cue.voice(); });
    for (SoundCue& cue : cues) {
        if (cue.voice()) continue;
        cue.volume *= kNoises;
        if (voice) cue.volume *= cue.name.starts_with("scream") || cue.name == "blast" ? kPainUnderVoice : !cue.place && cue.name == game.arsenal().spec().sound ? kShotUnderVoice : kUnderVoice;
    }
    remember(game);
    return cues;
}

void SoundDirector::remember(const Game& game) {
    elapsed_ = game.elapsed();
    shots_ = game.shots();
    clicks_ = game.arsenal().clicks();
    swings_ = game.arsenal().swings();
    has_axe_ = game.arsenal().has(WeaponKind::Axe);
    reloads_ = game.arsenal().reloads();
    weapon_ = game.arsenal().kind();
    const float spin = game.arsenal().spin();
    faster_ = spin > spin_ || spin == 1;
    spin_ = spin;
    feet_ = game.feet();
    phase_ = game.arrival().phase();
    walked_.clear();
    aiming_.clear();
    health_.clear();
    thrown_ = game.grenades().thrown();
    taken_ = game.pickups().taken();
    bounces_ = game.grenades().bounces();
    wounds_ = game.health().wounds();
    down_ = game.health().down();
    if (game.match()) left_ = game.match()->left();
    if (game.hunt()) left_ = game.hunt()->left();
    over_ = game.over();
    if (!game.mission()) return;
    const Mission& mission = *game.mission();
    for (const Hacker& hacker : mission.hackers()) {
        walked_.push_back(hacker.body.walked());
        health_[hacker.number] = hacker.health;
        if (hacker.aiming > 0) aiming_.insert(hacker.number);
    }
    wave_ = mission.wave();
    hackers_left_ = mission.hackers_left();
    kidnapped_ = game.lolo_carried();
    punches_ = mission.lolo().punches();
    lolo_has_axe_ = mission.lolo().has_axe();
    truck_ = mission.truck().state();
    state_ = mission.state();
}

void SoundDirector::hear_shot(const Game& game, std::vector<SoundCue>& cues) const {
    const WeaponKind kind = game.arsenal().kind();
    const bool axe = kind == WeaponKind::Axe;  // it was heard when the arms moved
    if (!axe) cues.push_back({game.arsenal().spec().sound, {}, kind == WeaponKind::MachineGun ? 0.6f : 0.8f});
    const auto hit = [&](HitKind kind) {
        return std::find_if(game.hits().begin(), game.hits().end(), [&](const Hit& one) { return one.kind == kind; });
    };
    if (const auto glass = hit(HitKind::Glass); glass != game.hits().end()) cues.push_back({"glass", glass->place, 1});
    if (game.mission())
        for (const Hacker& hacker : game.mission()->hackers())
            if (hacker.hurt == 1) {  // just now
                if (axe) cues.push_back({"axe_hit", {}, 0.9f});
                cues.push_back({hacker.alive() ? "hit" : "down", hacker.body.feet() + Vec3{0, 1, 0}});
                return;
            }
    if (const auto body = hit(HitKind::Hacker); (game.match() || game.hunt()) && body != game.hits().end()) {
        cues.push_back({axe ? "axe_hit" : "hit", body->place, 1});
        return;
    }
    if (const auto metal = hit(HitKind::Metal); metal != game.hits().end())
        cues.push_back({"metal", metal->place, 0.8f});
    else if (!game.hits().empty() && game.hits().back().kind != HitKind::Glass)
        cues.push_back({"wall", game.hits().back().place, 0.8f});
}

// The empty case touches the floor a little after the shot. When there are many, not all are heard.
void SoundDirector::hear_cases(const Game& game, float dt, std::vector<SoundCue>& cues) {
    if (case_ > 0 && (case_ -= dt) <= 0) cues.push_back({"case", game.feet(), 0.3f});
    if (game.shots() > shots_ && case_ <= 0 && game.arsenal().spec().reach == 0) case_ = game.arsenal().kind() == WeaponKind::Shotgun ? kShellFalls : kCaseFalls;
}

void SoundDirector::hear_weapon(const Arsenal& arsenal, std::vector<SoundCue>& cues) const {
    if (arsenal.clicks() > clicks_) cues.push_back({"empty", {}, 0.7f});
    if (arsenal.swings() > swings_) cues.push_back({arsenal.spec().sound, {}, 0.8f});
    if (arsenal.kind() != weapon_) cues.push_back({"take", {}, 0.6f});
    if (arsenal.spin() > spin_ && !faster_) cues.push_back({"barrels_start", {}, 0.6f});
    if (arsenal.spin() < spin_ && faster_) cues.push_back({"barrels_stop", {}, 0.6f});
    if (arsenal.reloads() == reloads_) return;
    const WeaponKind kind = arsenal.kind();
    cues.push_back({kind == WeaponKind::Shotgun ? "pump" : kind == WeaponKind::Pistol ? "reload_pistol" : "reload_machine_gun", {}, 0.8f});
}

// The click when they aim tells the player to hide. All the pellets of a shot make one sound.
void SoundDirector::hear_gunfire(const Game& game, std::vector<SoundCue>& cues) const {
    if (game.mission())
        for (const Hacker& hacker : game.mission()->hackers())
            if (hacker.alive() && hacker.aiming > 0 && !aiming_.contains(hacker.number)) cues.push_back({"aim", mouth(hacker), 1});
    std::set<int> heard;
    for (const Gunshot& shot : game.gunfire())
        if (heard.insert(shot.hacker).second) cues.push_back({Arsenal::spec(shot.weapon).sound, shot.from, shot.weapon == WeaponKind::MachineGun ? 0.7f : 1});
    if (!game.stray().empty()) cues.push_back({game.stray().front().kind == HitKind::Glass ? "glass" : "wall", game.stray().front().place, 0.7f});
    if (game.health().wounds() > wounds_) cues.push_back({"wound", {}, 0.9f});
    if (game.health().down() && !down_ && !game.match() && !game.hunt()) cues.push_back({"lost", {}, 0.6f});
}

void SoundDirector::hear_grenades(const Game& game, std::vector<SoundCue>& cues) const {
    const Grenades& grenades = game.grenades();
    if (grenades.thrown() > thrown_) cues.push_back({"axe", {}, 0.7f});  // the arm
    if (grenades.bounces() > bounces_ && !grenades.flying().empty()) cues.push_back({"bounce", grenades.flying().back().place, 0.7f});
    if (const auto what = game.just_taken(); what && game.pickups().taken() > taken_) cues.push_back({sound_of(*what), {}, 0.7f});
    for (const Vec3& place : game.blasts()) cues.push_back({"blast", place, 1});
    if (game.blasts().empty()) return;
    for (const Hit& hit : game.hits())
        if (hit.kind == HitKind::Glass) return cues.push_back({"glass", hit.place, 1});
}

// Each noise once, for the first thing that makes it.
void SoundDirector::hear_wreckage(const Game& game, std::vector<SoundCue>& cues) const {
    using Kind = Fragile::Kind;
    std::set<std::string> heard;
    for (const Wreckage::Break& one : game.wreckage().news()) {
        const Fragile& fragile = game.level().fragiles[one.what];
        const char* name = "crash";
        switch (fragile.kind) {
            case Kind::Screen: case Kind::Lamp: case Kind::Gadget: name = "glass"; break;
            case Kind::Rack: name = "metal"; break;
            case Kind::Plant: case Kind::Basin: case Kind::Cup: name = "plates"; break;
            case Kind::Extinguisher: name = "parachute"; break;  // the gas
            case Kind::Poster: case Kind::Cable: continue;
            default: break;
        }
        if (heard.insert(name).second) cues.push_back({name, fragile.middle(), fragile.kind == Kind::Cup ? 0.5f : 0.9f});
    }
}

// One scream at a time for each of them; the last one is always heard, but not without a head.
void SoundDirector::hear_pain(const Game& game, float dt, std::vector<SoundCue>& cues) {
    for (auto& [who, left] : crying_) left -= dt;
    float& player = crying_[-1];
    if (game.health().wounds() > wounds_ && player <= 0) {
        cues.push_back({"scream_player", {}, 0.9f});
        player = kScream;
    }
    if (!game.mission()) return;
    for (const Hacker& hacker : game.mission()->hackers()) {
        const auto before = health_.find(hacker.number);
        if (before == health_.end() || hacker.health >= before->second) continue;
        if (!hacker.alive()) {
            cues.push_back({"gore", hacker.body.feet() + Vec3{0, 1, 0}, 1});
            if (!hacker.headless) cues.push_back({"scream_death", mouth(hacker), 1});
        } else if (float& left = crying_[hacker.number]; left <= 0) {
            cues.push_back({"scream_hurt", mouth(hacker), 1});
            left = kScream;
        }
    }
}

// What the shots of another computer hit is also heard here: it comes later than the shot.
void SoundDirector::hear_others(const Game& game, float dt, std::vector<SoundCue>& cues) {
    if (game.players().size() < 2) return;
    bool rotor = false;
    for (std::size_t i = 0; i < game.players().size(); ++i) {
        const Player& player = game.players()[i];
        if (&player == &game.me()) continue;
        if (player.gone()) {
            others_.erase(i);
            continue;
        }
        const Vec3 feet = player.feet(), chest = feet + Vec3{0, 1.3f, 0};
        const Arsenal& arsenal = player.arsenal();
        const auto [found, is_new] = others_.try_emplace(i);
        Other& last = found->second;
        if (!is_new) {
            if (player.shots() > last.shots && arsenal.spec().reach == 0) cues.push_back({arsenal.spec().sound, chest, arsenal.kind() == WeaponKind::MachineGun ? 0.7f : 1});
            if (arsenal.swings() > last.swings) cues.push_back({arsenal.spec().sound, chest, 0.8f});
            if (player.down() && !last.down && game.hunt() && game.hunt()->is_lolo(static_cast<int>(i))) cues.push_back({"scream_player", chest, 1});
            else if (player.down() && !last.down && !player.aloft()) {
                cues.push_back({"gore", chest, 1});
                cues.push_back({"scream_death", chest, 1});
            } else if (player.health().wounds() > last.wounds) cues.push_back({"scream_player", chest, 0.9f});
            if (player.on_ground()) last.stride += std::hypot(feet.x - last.feet.x, feet.z - last.feet.z);
            if (last.stride > kPlayerStride) {
                last.stride = 0;
                const Vec3 way = feet - game.feet();
                if (std::sqrt(dot(way, way)) < kStepsHeard) cues.push_back({game.flood().wet(feet, game.elapsed()) ? "splash" : "step", feet, 0.35f});
            }
        }
        last = {player.shots(), arsenal.swings(), player.health().wounds(), last.stride, feet, player.down()};
        if (player.arrival().helicopter_here() && !game.arrival().helicopter_here() && !rotor) {
            rotor = true;
            rotor_ -= dt;
            if (rotor_ <= 0) {
                rotor_ = kBetweenRotors;
                cues.push_back({"rotor", player.arrival().helicopter(), 0.9f});
            }
        }
    }
    if (game.shots() > shots_ || !game.blasts().empty() || game.hits().empty()) return;
    std::set<HitKind> heard;
    for (const Hit& hit : game.hits()) {
        if (!heard.insert(hit.kind).second) continue;
        cues.push_back({hit.kind == HitKind::Glass ? "glass" : hit.kind == HitKind::Metal ? "metal" : hit.kind == HitKind::Hacker ? "hit" : "wall", hit.place, 0.8f});
    }
}

void SoundDirector::hear_match(const Deathmatch& match, int me, std::vector<SoundCue>& cues) const {
    if (left_ > kLastMinute && match.left() <= kLastMinute) cues.push_back({"alarm", {}, 0.4f});
    if (left_ > 0 && match.over()) cues.push_back({match.winner() == me ? "won" : "lost", {}, 0.6f});
}

// Lolo is a player, who talks with their friends: only what matters to everybody is said.
void SoundDirector::hear_hunt(const Game& game, float dt, std::vector<SoundCue>& cues) {
    const Hunt& hunt = *game.hunt();
    const bool lolo = hunt.with_lolo(static_cast<int>(&game.me() - game.players().data()));
    const auto say = [&](const char* line) { cues.push_back({line, mouth(*game.mission()), 1, true}); };
    if (left_ > kLastMinute && hunt.left() <= kLastMinute) cues.push_back({"alarm", {}, 0.4f});
    if (hunt.over()) {
        if (over_) return;
        const bool held = hunt.ending() == Hunt::End::Held;
        cues.push_back({held == lolo ? "won" : "lost", {}, 0.6f});
        return say(held ? "lolo_won" : "lolo_lost");
    }
    const bool carried = game.lolo_carried();
    silence_ -= dt;
    if (carried && !kidnapped_) cues.push_back({"danger", {}, 0.6f});
    if (carried && (!kidnapped_ || silence_ <= 0)) {
        silence_ = kBetweenLines;
        say("lolo_kidnapped");
    }
    if (!carried && kidnapped_ && !hunt.lolo_down()) say("lolo_freed");
}

void SoundDirector::hear_steps(const Game& game, std::vector<SoundCue>& cues) {
    if (game.on_ground()) stride_ += std::hypot(game.feet().x - feet_.x, game.feet().z - feet_.z);
    if (stride_ > kPlayerStride) {
        stride_ = 0;
        const bool wet = game.flood().wet(game.feet(), game.elapsed());
        cues.push_back({wet ? "splash" : "step", {}, wet ? 0.30f : 0.08f});
    }
    if (!game.mission()) return;
    const auto& hackers = game.mission()->hackers();
    if (hackers.size() < walked_.size()) return;  // some are gone: the others have moved in the list
    for (std::size_t i = 0; i < walked_.size(); ++i)
        if (std::floor(hackers[i].body.walked() / kHackerStride) > std::floor(walked_[i] / kHackerStride)) {
            const Vec3 way = hackers[i].body.feet() - game.feet();
            if (std::sqrt(dot(way, way)) >= kStepsHeard) continue;
            const bool wet = game.flood().wet(hackers[i].body.feet(), game.elapsed());
            cues.push_back({wet ? "splash" : "step", hackers[i].body.feet(), hackers[i].spec().steps});
        }
}

// Only the closest toilet is heard. The player has a word to say the first time, when nobody else talks.
void SoundDirector::hear_water(const Game& game, float dt, bool talking, std::vector<SoundCue>& cues) {
    water_ -= dt;
    float closest = kWaterHeard;
    std::optional<Vec3> from;
    for (const Flood::Source& source : game.flood().sources()) {
        const Vec3 way = source.bowl() - game.feet();
        if (const float far = std::sqrt(dot(way, way)); far < closest && std::abs(way.y) < 2) closest = far, from = source.bowl();
    }
    if (from && water_ <= 0) {
        water_ = kBetweenGushes;
        cues.push_back({"water", from, 0.6f});
    }
    if (wet_ || talking || game.won() || game.lost() || !game.flood().wet(game.feet(), game.elapsed())) return;
    if (std::any_of(cues.begin(), cues.end(), [](const SoundCue& cue) { return cue.voice(); })) return;
    wet_ = true;
    cues.push_back({"hero_flood", {}, 1, false, true});
}

void SoundDirector::hear_vehicles(const Game& game, float dt, std::vector<SoundCue>& cues) {
    const Arrival& arrival = game.arrival();
    rotor_ -= dt;
    if (arrival.helicopter_here() && rotor_ <= 0) {
        rotor_ = kBetweenRotors;
        cues.push_back({"rotor", arrival.helicopter(), 0.9f});
    }
    if (game.me().aloft() && rotor_ <= 0) {  // around the player
        rotor_ = kBetweenRotors;
        cues.push_back({"rotor", {}, 0.45f});
    }
    if (arrival.phase() == Arrival::Phase::Falling && phase_ == Arrival::Phase::Aboard) cues.push_back({"hero_jump", {}, 1, false, true});
    if (arrival.phase() == Arrival::Phase::Gliding && phase_ != Arrival::Phase::Gliding) cues.push_back({"parachute", {}, 0.7f});
    if (!arrival.flying() && phase_ != Arrival::Phase::Landed) cues.push_back({"landing", {}, 0.6f});
    if (!game.mission()) return;
    const Truck& truck = game.mission()->truck();
    engine_ -= dt;
    const bool moving = truck.state() == Truck::State::Arriving || truck.state() == Truck::State::Leaving;
    if (moving && engine_ <= 0) {
        engine_ = kBetweenEngines;
        cues.push_back({"engine", truck.place() + Vec3{0, 1, 0}, 1});
    }
    if (truck.state() == Truck::State::Parked && truck_ == Truck::State::Arriving) cues.push_back({"truck_doors", truck.way_in(), 1});
}

void SoundDirector::hear_mission(const Mission& mission, float dt, bool talking, std::vector<SoundCue>& cues) {
    const Vec3 lolo = mouth(mission);
    const auto say = [&](const char* line, float then) {
        cues.push_back({line, lolo, 1, true});
        silence_ = then;
    };
    const bool kidnapped = mission.kidnapper() != nullptr;
    const bool punched = mission.lolo().punches() > punches_;
    const bool axe = mission.lolo().has_axe();
    if (punched) cues.push_back({axe ? "axe_hit" : "punch", lolo, 1});

    if (mission.state() != Mission::State::Playing) {
        if (state_ != Mission::State::Playing) return;
        const bool won = mission.state() == Mission::State::Won;
        cues.push_back({won ? "won" : "lost", {}, 0.6f});
        say(won ? "lolo_won" : "lolo_lost", 0);
        return;
    }
    if (mission.wave() > wave_) cues.push_back({"alarm", {}, 0.4f});
    if (kidnapped && !kidnapped_) {
        cues.push_back({"danger", {}, 0.6f});
        return say("lolo_kidnapped", kBetweenCries);
    }
    if (!kidnapped && kidnapped_) return say("lolo_freed", kBetweenLines);
    // The last wave is followed by the victory, not by another one.
    if (mission.hackers_left() == 0 && hackers_left_ > 0 && mission.wave() < Mission::waves())
        return say("lolo_relieved", kBetweenLines);

    if (axe && !lolo_has_axe_) return say("lolo_axe", kBetweenLines);

    if (talking) return;
    const Hacker* boss = mission.boss();
    const auto boss_says = [&](const char* line) {
        cues.push_back({line, mouth(*boss), 1, false, false, true});
        boss_talks_next_ = false;
        silence_ = kBetweenLines / 2;
    };
    if (boss && !boss_known_) {
        boss_known_ = true;
        return boss_says("boss_here");
    }
    boss_known_ = boss != nullptr;
    if (punched && silence_ < kBetweenLines / 2) return say(axe ? "lolo_chop" : "lolo_punch", kBetweenLines);
    silence_ -= dt;
    if (silence_ > 0) return;
    if (boss && boss_talks_next_) return boss_says("boss_taunt");
    boss_talks_next_ = true;
    if (kidnapped) return say("lolo_kidnapped", kBetweenCries);
    if (mission.wave() > 0 && mission.hackers_left() == 0) return;  // calm between two waves

    float closest = std::numeric_limits<float>::infinity();
    for (const Hacker& hacker : mission.hackers()) {
        const Vec3 way = hacker.body.feet() - mission.lolo().body().feet();
        if (hacker.alive() && std::abs(way.y) < 1) closest = std::min(closest, std::sqrt(dot(way, way)));
    }
    say(closest < kClose ? "lolo_brave" : "lolo_help", kBetweenLines);
}

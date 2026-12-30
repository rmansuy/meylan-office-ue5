#include "game/sound_director.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

constexpr float kPlayerStride = 1.9f;  // metres between two steps
constexpr float kHackerStride = 0.7f;  // as their legs move
constexpr float kStepsHeard = 14.0f;   // metres
constexpr float kMouth = 1.2f;         // above the feet
constexpr float kBeforeFirstLine = 1.5f;
constexpr float kBetweenLines = 5.0f;
constexpr float kBetweenCries = 1.5f;  // once kidnapped
constexpr float kBetweenBlades = 0.11f;
constexpr float kBetweenEngines = 0.35f;
constexpr float kNoises = 0.6f;        // volume of all that is not a voice
constexpr float kUnderVoice = 0.12f;   // and while somebody talks
constexpr float kShotUnderVoice = 0.3f;  // the player must still feel the pistol
constexpr float kClose = 12.0f;        // Lolo sees the hackers and stands up to them

}  // namespace

Vec3 SoundDirector::mouth(const Mission& mission) { return mission.lolo().body().feet() + Vec3{0, kMouth, 0}; }

std::vector<SoundCue> SoundDirector::listen(const Game& game, float dt, bool talking) {
    std::vector<SoundCue> cues;
    if (!started_ || game.elapsed() < elapsed_) {  // a new game
        remember(game);
        started_ = true;
        stride_ = 0;
        silence_ = kBeforeFirstLine;
        rotor_ = engine_ = 0;
        return cues;
    }
    if (game.shots() > shots_) hear_shot(game, cues);
    hear_steps(game, cues);
    hear_vehicles(game, dt, cues);
    if (game.mission()) {
        // One voice at a time: Lolo lets the player jump first.
        const Arrival::Phase phase = game.arrival().phase();
        const bool jumping = phase == Arrival::Phase::Aboard || phase == Arrival::Phase::Falling;
        hear_mission(*game.mission(), dt, talking || jumping, cues);
    } else if (game.won() && game.targets_hit() > targets_hit_)
        cues.push_back({"won", {}, 0.6f});
    const bool voice = talking || std::any_of(cues.begin(), cues.end(), [](const SoundCue& cue) { return cue.voice(); });
    for (SoundCue& cue : cues) {
        if (cue.voice()) continue;
        cue.volume *= kNoises;
        if (voice) cue.volume *= cue.name == "shot" ? kShotUnderVoice : kUnderVoice;
    }
    remember(game);
    return cues;
}

void SoundDirector::remember(const Game& game) {
    elapsed_ = game.elapsed();
    shots_ = game.shots();
    targets_hit_ = game.targets_hit();
    feet_ = game.feet();
    phase_ = game.arrival().phase();
    walked_.clear();
    if (!game.mission()) return;
    const Mission& mission = *game.mission();
    for (const Hacker& hacker : mission.hackers()) walked_.push_back(hacker.body.walked());
    wave_ = mission.wave();
    hackers_left_ = mission.hackers_left();
    kidnapped_ = mission.kidnapper() != nullptr;
    punches_ = mission.lolo().punches();
    truck_ = mission.truck().state();
    state_ = mission.state();
}

void SoundDirector::hear_shot(const Game& game, std::vector<SoundCue>& cues) const {
    cues.push_back({"shot", {}, 0.8f});
    if (game.mission())
        for (const Hacker& hacker : game.mission()->hackers())
            if (hacker.hurt == 1) {  // just now
                cues.push_back({hacker.alive() ? "hit" : "down", hacker.body.feet() + Vec3{0, 1, 0}});
                return;
            }
    if (game.targets_hit() > targets_hit_)
        cues.push_back({"hit", {}, 0.7f});
    else if (!game.impacts().empty())
        cues.push_back({"wall", game.impacts().back(), 0.8f});
}

void SoundDirector::hear_steps(const Game& game, std::vector<SoundCue>& cues) {
    if (game.on_ground()) stride_ += std::hypot(game.feet().x - feet_.x, game.feet().z - feet_.z);
    if (stride_ > kPlayerStride) {
        stride_ = 0;
        cues.push_back({"step", {}, 0.08f});
    }
    if (!game.mission()) return;
    const auto& hackers = game.mission()->hackers();
    if (hackers.size() < walked_.size()) return;  // some are gone: the others have moved in the list
    for (std::size_t i = 0; i < walked_.size(); ++i)
        if (std::floor(hackers[i].body.walked() / kHackerStride) > std::floor(walked_[i] / kHackerStride)) {
            const Vec3 way = hackers[i].body.feet() - game.feet();
            if (std::sqrt(dot(way, way)) < kStepsHeard) cues.push_back({"step", hackers[i].body.feet(), 0.35f});
        }
}

void SoundDirector::hear_vehicles(const Game& game, float dt, std::vector<SoundCue>& cues) {
    const Arrival& arrival = game.arrival();
    rotor_ -= dt;
    if (arrival.helicopter_here() && rotor_ <= 0) {
        rotor_ = kBetweenBlades;
        cues.push_back({"rotor", arrival.helicopter(), 0.9f});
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
    if (punched) cues.push_back({"punch", lolo, 1});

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

    if (talking) return;
    if (punched && silence_ < kBetweenLines / 2) return say("lolo_punch", kBetweenLines);
    silence_ -= dt;
    if (silence_ > 0) return;
    if (kidnapped) return say("lolo_kidnapped", kBetweenCries);
    if (mission.wave() > 0 && mission.hackers_left() == 0) return;  // calm between two waves

    float closest = std::numeric_limits<float>::infinity();
    for (const Hacker& hacker : mission.hackers()) {
        const Vec3 way = hacker.body.feet() - mission.lolo().body().feet();
        if (hacker.alive() && std::abs(way.y) < 1) closest = std::min(closest, std::sqrt(dot(way, way)));
    }
    say(closest < kClose ? "lolo_brave" : "lolo_help", kBetweenLines);
}

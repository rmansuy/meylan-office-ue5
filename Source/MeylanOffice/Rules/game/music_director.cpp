#include "game/music_director.h"

#include <algorithm>

namespace {

constexpr float kLasts = 9.0f;  // seconds of music after the last shot, so that it does not stop and start all the time
constexpr float kLastMinute = 60.0f;
constexpr float kNear = 18.0f;  // metres: a hacker who sees the player from further does not matter yet

}  // namespace

bool MusicDirector::fighting(const Game& game, int shots, int wounds) {
    if (!game.mission()) {  // a deathmatch: the last minute is a fight
        const bool rival = std::any_of(game.hits().begin(), game.hits().end(), [](const Hit& hit) { return hit.kind == HitKind::Hacker; });
        return rival || game.shots() > shots || game.health().wounds() > wounds || (!game.match()->waiting() && game.match()->left() < kLastMinute);
    }
    const Mission& mission = *game.mission();
    if (mission.kidnapper() || mission.attacked() || game.health().wounds() > wounds || !mission.gunshots().empty()) return true;
    const auto& hackers = mission.hackers();
    // A shot in the air is not a fight.
    if (game.shots() > shots && std::any_of(hackers.begin(), hackers.end(), [](const Hacker& one) { return one.alive(); })) return true;
    return std::any_of(hackers.begin(), hackers.end(), [&](const Hacker& one) {
        const Vec3 way = one.body.feet() - game.feet();
        return one.alive() && one.sees_player && dot(way, way) < kNear * kNear;
    });
}

MusicDirector::Mood MusicDirector::follow(const Game& game, float dt) {
    if (game.elapsed() < elapsed_) *this = {};  // a new game
    const Mission* mission = game.mission();
    const bool played = mission ? mission->state() == Mission::State::Playing && !game.over() && !game.health().down() : game.match() && !game.match()->over();
    if (!played) {
        mood_ = game.ride().coming() ? Mood::Ending : Mood::Calm;
    } else {
        quiet_ = fighting(game, shots_, wounds_) ? 0 : quiet_ + dt;
        const bool calm = mood_ == Mood::Calm ? quiet_ > 0 : quiet_ > kLasts;
        const Mood now = mission && mission->boss() ? Mood::Boss : calm ? Mood::Calm : Mood::Fight;  // the boss never lets go
        if (now == Mood::Fight && mood_ == Mood::Calm) ++fights_;
        mood_ = now;
    }
    elapsed_ = game.elapsed();
    shots_ = game.shots();
    wounds_ = game.health().wounds();
    return mood_;
}

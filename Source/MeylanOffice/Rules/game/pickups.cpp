#include "game/pickups.h"

#include <algorithm>

#include "game/archive.h"

namespace {

constexpr float kNews = 2.5f;  // seconds

}  // namespace

Pickups::Pickups(const std::vector<PickupPlace>& places, Clock clock) : places_(places), clock_(clock), back_at_(places.size(), 0) {}

int Pickups::seconds_away(PickupKind kind) {
    switch (kind) {
    case PickupKind::Ammo:
    case PickupKind::Shotgun: return 20;
    case PickupKind::FirstAid: return 25;
    case PickupKind::Grenades: return 30;
    case PickupKind::Vest:
    case PickupKind::Axe: return 45;
    default: return 60;
    }
}

void Pickups::update(int now, float dt) {
    now_ = now;
    fade(dt);
}

void Pickups::fade(float dt) { news_ = std::max(0.0f, news_ - dt); }

void Pickups::take(std::size_t which, int player) {
    back_at_[which] = clock_ == Clock::Seconds ? now_ + seconds_away(places_[which].kind) : std::max(now_, 1) + kBackAfter;
    last_ = places_[which].kind;
    news_ = kNews;
    by_ = player;
    ++taken_;
}

std::optional<PickupKind> Pickups::news() const { return news_ > 0 ? std::optional(last_) : std::nullopt; }

void Pickups::sync(Archive& data) {
    for (int& back : back_at_) data.sync_short(back);
    for (int* value : {&now_, &taken_, &by_}) data.sync_short(*value);
    data.sync_choice(last_, PickupKind::Count);
    data.sync(news_);
}

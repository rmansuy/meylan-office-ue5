#include "game/pickups.h"

#include <algorithm>

#include "game/archive.h"

namespace {

constexpr float kNews = 2.5f;  // seconds

}  // namespace

Pickups::Pickups(const std::vector<PickupPlace>& places) : places_(places), back_at_(places.size(), 0) {}

void Pickups::update(int wave, float dt) {
    wave_ = wave;
    fade(dt);
}

void Pickups::fade(float dt) { news_ = std::max(0.0f, news_ - dt); }

void Pickups::take(std::size_t which, int player) {
    back_at_[which] = std::max(wave_, 1) + kBackAfter;
    last_ = places_[which].kind;
    news_ = kNews;
    by_ = player;
    ++taken_;
}

std::optional<PickupKind> Pickups::news() const { return news_ > 0 ? std::optional(last_) : std::nullopt; }

void Pickups::sync(Archive& data) {
    for (int& wave : back_at_) data.sync_short(wave);
    for (int* value : {&wave_, &taken_, &by_}) data.sync_short(*value);
    data.sync_choice(last_, PickupKind::Count);
    data.sync(news_);
}

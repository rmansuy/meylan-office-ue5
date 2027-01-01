#include "game/pickups.h"

#include <algorithm>

namespace {

constexpr float kNews = 2.5f;  // seconds

}  // namespace

Pickups::Pickups(const std::vector<PickupPlace>& places) : places_(places), back_at_(places.size(), 0) {}

void Pickups::update(int wave, float dt) {
    wave_ = wave;
    news_ = std::max(0.0f, news_ - dt);
}

void Pickups::take(std::size_t which) {
    back_at_[which] = std::max(wave_, 1) + kBackAfter;
    last_ = places_[which].kind;
    news_ = kNews;
    ++taken_;
}

std::optional<PickupKind> Pickups::news() const { return news_ > 0 ? std::optional(last_) : std::nullopt; }

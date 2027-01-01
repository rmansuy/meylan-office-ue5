#include "game/deathmatch.h"

#include <algorithm>
#include <cmath>

#include "game/archive.h"

namespace {

constexpr float kHurts = 0.65f;       // of what a hacker suffers
constexpr float kNews = 6.0f;         // seconds
constexpr std::size_t kMostNews = 4;
constexpr std::size_t kMost = 32;     // fighters, in a packet

}  // namespace

const Deathmatch::Fighter* Deathmatch::find(int player) const {
    return player >= 0 && player < static_cast<int>(fighters_.size()) ? &fighters_[static_cast<std::size_t>(player)] : nullptr;
}

void Deathmatch::join(int player) {
    if (player >= static_cast<int>(fighters_.size())) fighters_.resize(static_cast<std::size_t>(player) + 1);
    Fighter& one = fighters_[static_cast<std::size_t>(player)];
    one = {};
    one.here = true;
    one.safe = kProtected;
}

void Deathmatch::leave(int player) {
    if (find(player)) fighters_[static_cast<std::size_t>(player)] = {};
}

void Deathmatch::update(float dt) {
    for (Kill& kill : news_) kill.age += dt;
    std::erase_if(news_, [](const Kill& kill) { return kill.age > kNews; });
    if (over()) {
        over_for_ += dt;
        return;
    }
    for (Fighter& one : fighters_) {
        one.back = std::max(0.0f, one.back - dt);
        one.safe = std::max(0.0f, one.safe - dt);
    }
    if (!waiting()) left_ = std::max(0.0f, left_ - dt);
}

void Deathmatch::fall(int victim, int killer, WeaponKind weapon) {
    if (over() || !find(victim) || find(victim)->down) return;
    Fighter& one = fighters_[static_cast<std::size_t>(victim)];
    one.down = true;
    one.back = kBeforeBack;
    ++one.score.falls;
    if (killer == victim || !find(killer) || !find(killer)->here) killer = kNobody;
    if (killer != kNobody) ++fighters_[static_cast<std::size_t>(killer)].score.kills;
    if (news_.size() == kMostNews) news_.erase(news_.begin());
    news_.push_back({killer, victim, weapon, 0});
}

void Deathmatch::attack(int player) {
    if (find(player)) fighters_[static_cast<std::size_t>(player)].safe = 0;
}

bool Deathmatch::must_come_back(int player) const {
    const Fighter* one = find(player);
    return one && one->here && one->down && one->back <= 0 && !over();
}

void Deathmatch::come_back(int player) {
    if (!find(player)) return;
    Fighter& one = fighters_[static_cast<std::size_t>(player)];
    one.down = false;
    one.safe = kProtected;
}

bool Deathmatch::waiting() const {
    return std::count_if(fighters_.begin(), fighters_.end(), [](const Fighter& one) { return one.here; }) < 2;
}

bool Deathmatch::is_protected(int player) const { return find(player) && find(player)->safe > 0; }

float Deathmatch::before_back(int player) const { return find(player) && find(player)->down ? find(player)->back : 0; }

Deathmatch::Score Deathmatch::score(int player) const { return find(player) ? find(player)->score : Score{}; }

std::vector<int> Deathmatch::ranking() const {
    std::vector<int> all;
    for (int i = 0; i < static_cast<int>(fighters_.size()); ++i)
        if (find(i)->here) all.push_back(i);
    std::stable_sort(all.begin(), all.end(), [this](int a, int b) {
        const Score first = score(a), second = score(b);
        return first.kills != second.kills ? first.kills > second.kills : first.falls < second.falls;
    });
    return all;
}

int Deathmatch::winner() const {
    const std::vector<int> all = ranking();
    if (all.empty()) return kNobody;
    if (all.size() == 1) return all[0];
    const Score first = score(all[0]), second = score(all[1]);
    return first.kills == second.kills && first.falls == second.falls ? kNobody : all[0];
}

int Deathmatch::damage(int to_a_hacker) { return static_cast<int>(std::lround(static_cast<float>(to_a_hacker) * kHurts)); }

void Deathmatch::sync(Archive& data) {
    data.sync(left_);
    data.sync(over_for_);
    fighters_.resize(data.sync_count(fighters_.size(), kMost));
    for (Fighter& one : fighters_) {
        data.sync(one.here);
        data.sync(one.down);
        data.sync_short(one.score.kills);
        data.sync_short(one.score.falls);
        data.sync(one.back);
        data.sync(one.safe);
    }
    news_.resize(data.sync_count(news_.size(), kMostNews));
    for (Kill& kill : news_) {
        data.sync_short(kill.killer);
        data.sync_short(kill.victim);
        data.sync_choice(kill.weapon, static_cast<WeaponKind>(static_cast<int>(WeaponKind::Count) + 1));
        data.sync(kill.age);
    }
}

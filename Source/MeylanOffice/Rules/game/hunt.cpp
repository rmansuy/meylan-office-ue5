#include "game/hunt.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "game/archive.h"

namespace {

constexpr float kResists = 3.0f;       // Lolo is as strong as three hackers
constexpr float kClick = 0.022f;       // of what Lolo needs to break free
constexpr float kFastestClicks = 0.09f;  // seconds between two that count
constexpr float kTires = 0.02f;        // lost each second in the arms of a hacker
constexpr float kAlone = 0.05f;        // won each second on the floor, when nobody holds Lolo
constexpr float kHelped = 0.3f;        // won each second with the help of Roro
constexpr float kSeesFall = 4.0f;      // seconds on the floor, for Roro, before they are in the helicopter again
constexpr float kHarder = 0.8f;        // each time after the first one
constexpr float kHardest = 0.4f;
constexpr std::size_t kMost = 32;      // members, in a packet

}  // namespace

const Hunt::Member* Hunt::find(int player) const {
    return player >= 0 && player < static_cast<int>(members_.size()) ? &members_[static_cast<std::size_t>(player)] : nullptr;
}

Hunt::Member* Hunt::find(int player) { return const_cast<Member*>(std::as_const(*this).find(player)); }

void Hunt::join(int player) {
    if (player >= static_cast<int>(members_.size())) members_.resize(static_cast<std::size_t>(player) + 1);
    Member& one = members_[static_cast<std::size_t>(player)];
    one = {};
    one.here = true;
    one.safe = kProtected;
    if (lolo_ == kNobody) lolo_ = player;
    else if (rescue_ && roro_ == kNobody) call_roro(player);
}

void Hunt::call_roro(int player) {
    roro_ = player;
    Member& one = *find(player);
    one.down = true;
    one.back = std::max(kBeforeBack, kRoroComes - (kLasts - left_));
}

bool Hunt::roro_waits() const {
    const Member* one = find(roro_);
    return one && one->down && (one->back < kRoroBack - kSeesFall || !one->fell);
}

void Hunt::leave(int player) {
    if (!find(player)) return;
    if (carrier_ == player) drop();
    *find(player) = {};
    if (roro_ == player) roro_ = kNobody;  // until somebody else joins, or the next round
}

void Hunt::next_round() {
    const int count = static_cast<int>(members_.size());
    for (Member& one : members_) one.down = one.fell = false, one.back = one.stunned = 0, one.safe = kProtected;
    const int before = lolo_;
    lolo_ = roro_ = kNobody;
    for (int step = 1; step <= count && lolo_ == kNobody; ++step)
        if (const int next = (before + step) % count; here(next)) lolo_ = next;
    carrier_ = kNobody;
    falls_ = 0;
    grabbing_ = freed_ = clicked_ = over_for_ = 0;
    left_ = kLasts;
    end_ = End::None;
    for (int step = 1; rescue_ && step < count && roro_ == kNobody; ++step)
        if (const int next = (lolo_ + step) % count; here(next)) call_roro(next);
}

void Hunt::update(float dt) {
    if (over()) {
        over_for_ += dt;
        return;
    }
    for (Member& one : members_)
        for (float* time : {&one.back, &one.safe, &one.stunned}) *time = std::max(0.0f, *time - dt);
    left_ = std::max(0.0f, left_ - dt);
    // In the arms of a hacker when the time is over: they still have a chance to reach the truck.
    if (left_ <= 0 && !lolo_down()) end(End::Held);
}

int Hunt::hackers_to_add() const {
    int played = 0;
    for (int i = 0; i < static_cast<int>(members_.size()); ++i) played += here(i) && !with_lolo(i);
    const Member* friend_of_lolo = find(roro_);
    return std::max(0, kTeam + (friend_of_lolo && !friend_of_lolo->down ? kMore : 0) - played);
}

void Hunt::fall(int player) {
    Member* one = find(player);
    if (over() || !one || one->down) return;
    one->down = one->fell = true;
    one->back = is_roro(player) ? kRoroBack : kBeforeBack;
    if (is_lolo(player)) freed_ = grabbing_ = 0, clicked_ = 1;
    if (carrier_ == player) drop();
}

bool Hunt::must_come_back(int player) const {
    const Member* one = find(player);
    return one && one->here && one->down && one->back <= 0 && !is_lolo(player) && !over();
}

void Hunt::come_back(int player) {
    Member* one = find(player);
    if (!one) return;
    one->down = false;
    one->safe = kProtected;
    one->stunned = 0;
}

float Hunt::before_back(int player) const { return find(player) && find(player)->down ? find(player)->back : 0; }

bool Hunt::is_protected(int player) const { return find(player) && find(player)->safe > 0; }

bool Hunt::is_stunned(int player) const { return find(player) && find(player)->stunned > 0; }

void Hunt::attack(int player) {
    if (Member* one = find(player)) one->safe = 0;
}

bool Hunt::lolo_down() const { return find(lolo_) && find(lolo_)->down; }

void Hunt::struggle(bool pulled, bool carried, float dt) {
    clicked_ += dt;
    const bool click = pulled && !pulled_ && clicked_ >= kFastestClicks;
    pulled_ = pulled;
    if (!lolo_down() || over()) return;
    if (click) clicked_ = 0;
    const float strength = std::max(kHardest, std::pow(kHarder, static_cast<float>(falls_)));
    freed_ = std::clamp(freed_ + (click ? kClick * strength : 0) + (carried ? -kTires : kAlone) * dt, 0.0f, 1.0f);
}

void Hunt::help(float dt) {
    if (lolo_down() && !over()) freed_ = std::min(1.0f, freed_ + kHelped * dt);
}

void Hunt::grab(int player, float dt) {
    if (carrier_ != kNobody || !lolo_down() || with_lolo(player) || is_stunned(player)) return;
    grabbing_ += dt;
    if (grabbing_ < kGrabs) return;
    carrier_ = player;
    grabbing_ = 0;
}

void Hunt::drop() {
    carrier_ = kNobody;
    grabbing_ = 0;
}

void Hunt::rise() {
    if (Member* one = find(carrier_)) one->stunned = kStunned;
    drop();
    freed_ = 0;
    ++falls_;
    come_back(lolo_);
}

void Hunt::end(End how) {
    if (over()) return;
    end_ = how;
    if (Member* one = find(lolo_)) one->held = kLasts - left_;
}

float Hunt::held(int player) const { return find(player) ? find(player)->held : kNever; }

std::vector<int> Hunt::ranking() const {
    std::vector<int> all;
    for (int i = 0; i < static_cast<int>(members_.size()); ++i)
        if (find(i)->here) all.push_back(i);
    std::stable_sort(all.begin(), all.end(), [this](int a, int b) { return held(a) > held(b); });
    return all;
}

int Hunt::damage_to_lolo(int to_a_player) { return std::max(1, static_cast<int>(std::lround(static_cast<float>(to_a_player) / kResists))); }

void Hunt::sync(Archive& data) {
    members_.resize(data.sync_count(members_.size(), kMost));
    for (Member& one : members_) {
        data.sync(one.here);
        data.sync(one.down);
        data.sync(one.fell);
        for (float* value : {&one.back, &one.safe, &one.stunned, &one.held}) data.sync(*value);
    }
    for (int* who : {&lolo_, &carrier_, &roro_}) {
        data.sync_short(*who);
        if (*who < kNobody || *who >= static_cast<int>(members_.size())) throw std::runtime_error("a packet names a player who is not there");
    }
    data.sync(freed_);
    data.sync(left_);
    data.sync(over_for_);
    data.sync_choice(end_, static_cast<End>(static_cast<int>(End::Taken) + 1));
}

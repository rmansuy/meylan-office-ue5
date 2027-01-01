#include "game/arsenal.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

#include "game/archive.h"

namespace {

constexpr int kCount = static_cast<int>(WeaponKind::Count);
constexpr float kChange = 0.5f;     // seconds, down with one weapon and up with the other
constexpr float kGoDown = 0.22f;    // part of the reload spent going down, and as much coming back
constexpr float kPumpDown = 0.25f;  // the pump is worked in front of the eyes
constexpr float kSpinDown = 1.3f;   // seconds for the barrels to stop
constexpr float kFastest = 26.0f;   // radians each second
constexpr float kSettle = 0.3f;     // seconds for the strongest recoil

// A hacker has 100 points of health.
constexpr std::array<WeaponSpec, kCount> kSpecs{{
    {"PISTOL", "shot", 7, 0.2f, false, false, 1.3f, 1, 0, {50, 100}, 0, 1},
    {"SHOTGUN", "shotgun", 1, 0.2f, false, true, 0.95f, 9, 0.055f, {18, 34, 4, 18, true}, 0, 2.4f},
    {"MACHINE GUN", "machine_gun", 100, 0.06f, true, false, 2.8f, 1, 0.022f, {22, 60}, 0.45f, 0.4f},
    {"AXE", "axe", 1, 0.65f, true, false, 0, 1, 0, {100, 200, 1000, 1000, true}, 0, 1, 2.2f, 0.16f},
}};
constexpr std::array<AmmoSpec, kCount> kAmmo{{{-1, -1, 0, 0}, {16, 32, 6, 12}, {100, 300, 50, 100}, {-1, -1, 0, 0}}};

}  // namespace

Arsenal::Arsenal() {
    for (int i = 0; i < kCount; ++i) {
        rounds_[static_cast<std::size_t>(i)] = kSpecs[static_cast<std::size_t>(i)].magazine;
        spare_[static_cast<std::size_t>(i)] = kAmmo[static_cast<std::size_t>(i)].first;
    }
}

Arsenal Arsenal::only_pistol() {
    Arsenal arsenal;
    for (std::size_t i = 0; i < arsenal.has_.size(); ++i) {
        arsenal.has_[i] = i == static_cast<std::size_t>(WeaponKind::Pistol);
        if (!arsenal.has_[i]) arsenal.spare_[i] = std::min(arsenal.spare_[i], 0);
    }
    return arsenal;
}

const WeaponSpec& Arsenal::spec(WeaponKind kind) { return kSpecs[static_cast<std::size_t>(kind)]; }

const AmmoSpec& Arsenal::ammo(WeaponKind kind) { return kAmmo[static_cast<std::size_t>(kind)]; }

bool Arsenal::needs_ammo() const {
    for (std::size_t i = 0; i < spare_.size(); ++i)
        if (has_[i] && spare_[i] < kAmmo[i].most) return true;
    return false;
}

void Arsenal::receive(int AmmoSpec::*how_many) {
    for (std::size_t i = 0; i < spare_.size(); ++i)
        if (has_[i] && spare_[i] >= 0) spare_[i] = std::min(kAmmo[i].most, spare_[i] + kAmmo[i].*how_many);
}

void Arsenal::find_ammo() { receive(&AmmoSpec::each_box); }

void Arsenal::start_wave(int wave) {
    if (wave <= wave_) return;
    wave_ = wave;
    receive(&AmmoSpec::each_wave);
}

bool Arsenal::update(const Wish& wish, float dt) {
    recoil_ = std::max(0.0f, recoil_ - dt / std::clamp(spec().between_shots, 0.1f, kSettle));
    ready_in_ = std::max(-dt, ready_in_ - dt);  // what is below 0 is given to the next shot
    if (!wish.shoot) pulled_ = false;

    choose(wish);
    turn_barrels(wish.shoot && change_left_ == 0 && reload_left_ == 0 && left() > 0, dt);
    if (change_left_ > 0) {
        const float before = change_left_;
        change_left_ = std::max(0.0f, change_left_ - dt);
        if (before > kChange / 2 && change_left_ <= kChange / 2) {
            kind_ = wanted_;
            recoil_ = spin_ = 0;
        }
        return false;
    }

    if (reload_left_ > 0) {
        reload_left_ = std::max(0.0f, reload_left_ - dt);
        if (reload_left_ == 0) reload();
        return false;
    }
    if (strike_in_ > 0) {
        strike_in_ = std::max(0.0f, strike_in_ - dt);
        return strike_in_ == 0;
    }
    if (ready_in_ > 0) return false;
    if (spare() != 0 && (spec().pump ? left() == 0 : wish.reload && left() < spec().magazine)) {
        start_reload();
        return false;
    }
    if (!wish.shoot || pulled_) return false;
    if (left() == 0) {
        pulled_ = true;
        ++clicks_;
        return false;
    }
    if (spec().spin_up > 0 && spin_ < 1) return false;
    pulled_ = !spec().automatic;
    if (spec().reach > 0) {
        ++swings_;
        strike_in_ = spec().strike;
        ready_in_ = spec().between_shots;
        return false;
    }
    --left();
    ready_in_ += spec().between_shots;
    recoil_ = 1;
    return true;
}

void Arsenal::find(WeaponKind kind) {
    const auto i = static_cast<std::size_t>(kind);
    if (spare_[i] >= 0) spare_[i] = std::min(kAmmo[i].most, spare_[i] + kAmmo[i].each_box);
    if (has_[i]) return;
    has_[i] = true;
    choose({.take = kind});
}

void Arsenal::choose(const Wish& wish) {
    WeaponKind wanted = wish.take.value_or(wanted_);
    if (wish.next != 0)
        do wanted = static_cast<WeaponKind>(((static_cast<int>(wanted) + wish.next) % kCount + kCount) % kCount);
        while (!has(wanted));
    if (wanted == wanted_ || !has(wanted)) return;
    wanted_ = wanted;
    reload_left_ = 0;  // to be started again
    strike_in_ = 0;
    // Already going down: only what comes up changes. Coming up: down again from there.
    if (change_left_ == 0) change_left_ = kChange;
    else if (change_left_ <= kChange / 2) change_left_ = kChange - change_left_ + 0.001f;
}

void Arsenal::turn_barrels(bool wanted, float dt) {
    if (spec().spin_up <= 0) return;
    spin_ = std::clamp(spin_ + (wanted ? dt / spec().spin_up : -dt / kSpinDown), 0.0f, 1.0f);
    turned_ = std::fmod(turned_ + spin_ * kFastest * dt, 2 * std::numbers::pi_v<float>);
}

void Arsenal::start_reload() {
    reload_left_ = spec().reload;
    ++reloads_;
}

void Arsenal::reload() {
    int& spare = spare_[static_cast<std::size_t>(kind_)];
    const int missing = spec().magazine - left(), taken = spare < 0 ? missing : std::min(missing, spare);
    left() += taken;
    if (spare > 0) spare -= taken;
}

float Arsenal::swing() const { return spec().reach > 0 && ready_in_ > 0 ? 1 - ready_in_ / spec().between_shots : 0; }

float Arsenal::reloaded() const { return reload_left_ > 0 ? 1 - reload_left_ / spec().reload : 1; }

float Arsenal::lowered() const {
    if (change_left_ > 0) return 1 - std::abs(change_left_ / kChange * 2 - 1);
    if (reload_left_ <= 0) return 0;
    const float done = reloaded();
    const float down = std::min({done / kGoDown, (1 - done) / kGoDown, 1.0f});
    return spec().pump ? down * kPumpDown : down;
}

void Arsenal::sync(Archive& data) {
    data.sync_choice(kind_, WeaponKind::Count);
    data.sync_choice(wanted_, WeaponKind::Count);
    for (int& rounds : rounds_) data.sync_short(rounds);
    for (int& spare : spare_) data.sync_short(spare);
    data.sync_short(wave_);
    for (float* value : {&reload_left_, &change_left_, &ready_in_, &recoil_, &spin_, &turned_, &strike_in_}) data.sync(*value);
    data.sync(pulled_);
    for (bool& one : has_) data.sync(one);
    if (!has(kind_) || !has(wanted_)) throw std::runtime_error("a packet gives a weapon that was not found");
    for (int* count : {&swings_, &clicks_, &reloads_}) data.sync(*count);
}

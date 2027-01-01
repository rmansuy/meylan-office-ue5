#include "game/host.h"

#include <algorithm>
#include <stdexcept>

namespace {

constexpr std::size_t kMostWaiting = 120;  // commands of a guest
constexpr float kFaster = 1.1f;            // no two clocks are quite the same
constexpr float kLate = 0.5f;              // seconds that a guest may catch up

}  // namespace

Host::Host(Game& game) : game_(game), map_(game.level().fingerprint) {}

int Host::join() {
    const int player = static_cast<int>(game_.join());
    guests_[player] = {};
    return player;
}

void Host::leave(int player) {
    if (guests_.erase(player) == 0) return;
    packets_.erase(player);
    game_.leave(static_cast<std::size_t>(player));
}

void Host::hear(int player, const Archive::Bytes& packet) {
    const auto found = guests_.find(player);
    if (found == guests_.end()) return;
    Guest& guest = found->second;
    try {
        Archive data(packet);
        std::uint8_t version = 0;
        std::uint32_t map = 0, number = 0;
        bool again = false;
        data.sync(version);
        if (version != kVersion) return;  // they learn it from our packets
        data.sync(map);
        data.sync(number);
        data.sync(again);
        std::vector<Command> read(data.sync_count(0, kMostWaiting));
        for (Command& one : read) one.sync(data);
        if (!data.over()) return;
        // They send again what we may have missed.
        for (const Command& one : read) {
            if (number++ <= guest.received || guest.asked.size() == kMostWaiting) continue;
            guest.received = number - 1;
            guest.asked.push_back(one);
        }
        if (again && game_.may_start_again() && !guest.asked.empty()) guest.asked.back().controls.restart = true;
    } catch (const std::runtime_error&) {
    }
}

std::vector<Command> Host::take(Guest& guest, float dt) {
    guest.allowed = std::min(guest.allowed + dt * kFaster, kLate);
    std::vector<Command> taken;
    while (!guest.asked.empty() && guest.allowed > 0) {
        taken.push_back(guest.asked.front());
        guest.allowed -= taken.back().seconds;
        guest.asked.pop_front();
    }
    guest.done = guest.received - static_cast<std::uint32_t>(guest.asked.size());
    return taken;
}

void Host::play(const Controls& mine, float dt) {
    // The guests live as long as this computer, even when its pictures are slow.
    for (const Command& now : Command::split(mine, dt)) {
        std::vector<std::vector<Command>> all(game_.players().size());
        all[0] = {now};
        for (auto& [player, guest] : guests_) all[static_cast<std::size_t>(player)] = take(guest, now.seconds);
        game_.play(all, now.seconds);
        now_.add(game_.events());
    }
    packets_.clear();
    next_ -= dt;
    if (next_ > 0) return;
    next_ = std::max(next_ + kBetweenPackets, 0.0f);
    tell();
}

void Host::tell() {
    ++told_;
    for (auto& [player, guest] : guests_) {
        Archive data;
        std::uint8_t version = kVersion, number = static_cast<std::uint8_t>(player);
        std::uint32_t story = game_.story();
        Mode mode = game_.mode();
        data.sync(version);
        data.sync(map_);
        data.sync(told_);
        data.sync(story);
        data.sync_choice(mode, Mode::Count);
        data.sync(number);
        data.sync(guest.done);
        game_.sync(data);
        before_.sync(data);  // once more, if the packet before was lost
        now_.sync(data);
        packets_[player] = data.bytes();
    }
    before_ = std::move(now_);
    now_ = {};
}

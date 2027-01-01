#include "game/guest.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "game/host.h"

namespace {

constexpr std::size_t kMostWaiting = 120;  // commands: two seconds
constexpr float kSilence = 4.0f;           // seconds
constexpr float kFurther = 1.9f;           // how far the others go on when a packet is late

}  // namespace

Guest::Guest(Game& game) : game_(game), map_(game.level().fingerprint) {}

void Guest::hear(Archive::Bytes packet) { heard_.push_back(std::move(packet)); }

void Guest::read(const Archive::Bytes& packet) {
    Archive data(packet);
    std::uint8_t version = 0;
    std::uint32_t map = 0;
    News news;
    data.sync(version);
    if (version == Host::kVersion) data.sync(map);
    if (version != Host::kVersion || map != map_) {
        state_ = State::OtherVersion;
        return;
    }
    data.sync(news.told);
    data.sync(news.story);
    data.sync_choice(news.mode, Mode::Count);
    data.sync(news.player);
    data.sync(news.done);
    if (news.told <= told_) return;  // an old one, that comes late
    if (state_ == State::Waiting || news.story != story_) {
        game_.copy_again(news.story, news.mode);
        events_ = {};
        again_ = false;
    }
    game_.copy(data, news.player);
    Events before, now;
    before.sync(data);
    now.sync(data);
    if (told_ > 0 && news.told > told_ + 1) events_.add(before);
    events_.add(now);
    told_ = news.told;
    story_ = news.story;
    state_ = State::Playing;
    since_ = 0;
    // What the host has done is over; the rest is done again, from where it says.
    const std::uint32_t first = last_ + 1 - static_cast<std::uint32_t>(asked_.size());
    for (std::uint32_t number = first; number <= news.done && !asked_.empty(); ++number) asked_.pop_front();
    for (const Command& one : asked_) game_.predict(one);
}

void Guest::play(const Controls& mine, float dt) {
    since_ += dt;
    game_.begin_copy(dt);
    for (const Archive::Bytes& packet : std::exchange(heard_, {})) {
        try {
            read(packet);
        } catch (const std::runtime_error&) {
        }
    }
    if (state_ == State::Waiting || state_ == State::OtherVersion) return;
    state_ = since_ > kSilence ? State::Silent : State::Playing;
    game_.show(std::exchange(events_, {}));
    again_ = again_ || (mine.restart && game_.may_start_again());
    for (Command& now : Command::split(mine, dt, seen_)) {
        now.controls.restart = false;
        asked_.push_back(now);
        ++last_;
        game_.predict(now);
    }
    while (asked_.size() > kMostWaiting) asked_.pop_front();
    const float part = std::min(since_ / Host::kBetweenPackets, kFurther);
    game_.glide(part);
    seen_ = std::max(0.0f, game_.told() + (part - 1) * Host::kBetweenPackets);
}

Archive::Bytes Guest::packet() const {
    Archive data;
    std::uint8_t version = Host::kVersion;
    std::uint32_t map = map_, first = last_ + 1 - static_cast<std::uint32_t>(asked_.size());
    bool again = again_;
    data.sync(version);
    data.sync(map);
    data.sync(first);
    data.sync(again);
    data.sync_count(asked_.size(), kMostWaiting);
    for (Command one : asked_) one.sync(data);
    return data.bytes();
}

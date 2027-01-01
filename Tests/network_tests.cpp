// The packets between the computers, and a game played on two of them with a slow network that loses some.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "game/guest.h"
#include "game/host.h"
#include "game/sound_director.h"
#include "support.h"
#include "tests.h"

namespace {

constexpr float kFrame = 1.0f / 60;

Level on_the_ground() {
    Level level = meylan();
    level.player_drop = 0;
    return level;
}

float far(Vec3 a, Vec3 b) { return std::sqrt(dot(a - b, a - b)); }

// Keeps the packets for a while, and loses one out of `loses`.
class SlowNetwork {
public:
    SlowNetwork(int frames, int loses) : frames_(frames), loses_(loses) {}

    void send(const Archive::Bytes& packet) {
        if (++sent_ % loses_ != 0) coming_.push_back({now_ + frames_, packet});
        largest = std::max(largest, packet.size());
    }
    std::vector<Archive::Bytes> receive() {
        ++now_;
        std::vector<Archive::Bytes> here;
        while (!coming_.empty() && coming_.front().when <= now_) {
            here.push_back(coming_.front().packet);
            coming_.pop_front();
        }
        return here;
    }
    std::size_t largest = 0;

private:
    struct Coming {
        int when;
        Archive::Bytes packet;
    };
    std::deque<Coming> coming_;
    int frames_, loses_, now_ = 0, sent_ = 0;
};

// Two computers.
struct Two {
    explicit Two(const Level& level, int frames = 6, int loses = 9)
        : there(level), here(level), host(there), guest(here), to_host(frames, loses), to_guest(frames, loses), number(host.join()) {}

    void play(const Controls& theirs, const Controls& mine) {
        for (const auto& packet : to_host.receive()) host.hear(number, packet);
        host.play(theirs, kFrame);
        if (const auto found = host.packets().find(number); found != host.packets().end()) to_guest.send(found->second);
        for (auto& packet : to_guest.receive()) guest.hear(packet);
        guest.play(mine, kFrame);
        to_host.send(guest.packet());
    }

    Game there, here;
    Host host;
    Guest guest;
    SlowNetwork to_host, to_guest;
    int number;
};

void bytes_come_back_the_same() {
    Archive out;
    bool yes = true;
    int number = -123456, small = -321;
    float value = 12.345f, part = 0.5f;
    Vec3 place{1, -2, 3.5f}, way = normalize({1, 2, -3});
    WeaponKind kind = WeaponKind::Shotgun;
    const auto sync = [&](Archive& data) {
        data.sync(yes), data.sync(number), data.sync_short(small), data.sync(value), data.sync_part(part), data.sync(place), data.sync_way(way), data.sync_choice(kind, WeaponKind::Count);
    };
    sync(out);
    yes = false, number = small = 0, value = part = 0, place = way = {}, kind = WeaponKind::Pistol;
    Archive in(out.bytes());
    sync(in);
    CHECK(in.over() && yes && number == -123456 && small == -321 && value == 12.345f && std::abs(part - 0.5f) < 0.005f);
    CHECK(far(place, {1, -2, 3.5f}) == 0 && far(way, normalize({1, 2, -3})) < 0.001f && kind == WeaponKind::Shotgun);
}

void wrong_bytes_are_refused() {
    const auto refuses = [](Archive::Bytes bytes, auto read) {
        Archive data(std::move(bytes));
        try {
            read(data);
        } catch (const std::runtime_error&) {
            return true;
        }
        return false;
    };
    CHECK(refuses({1, 2}, [](Archive& data) { float value = 0; data.sync(value); }));
    CHECK(refuses({0, 0, 0xc0, 0x7f}, [](Archive& data) { float value = 0; data.sync(value); }));  // not a number
    CHECK(refuses({200}, [](Archive& data) { WeaponKind kind = WeaponKind::Pistol; data.sync_choice(kind, WeaponKind::Count); }));
    CHECK(refuses({255, 255}, [](Archive& data) { data.sync_count(0, 10); }));

    // Whatever the bytes are, the two computers go on.
    Two two(on_the_ground(), 1, 1000);
    for (int i = 0; i < 20; ++i) two.play({}, {});
    const Archive::Bytes good = two.guest.packet();
    std::uint32_t dice = 7;
    for (int i = 0; i < 3000; ++i) {
        Archive::Bytes bad = good;
        for (int k = 0; k < 4; ++k) dice = dice * 1664525u + 1013904223u, bad[(dice >> 8) % bad.size()] = static_cast<std::uint8_t>(dice >> 24);
        bad.resize(bad.size() - dice % 3);
        two.host.hear(two.number, bad);
        two.host.hear(7, bad);  // nobody has this number
        two.host.play({}, 0.001f);
        for (auto packet : two.host.packets()) {
            for (int k = 0; k < 4; ++k) dice = dice * 1664525u + 1013904223u, packet.second[(dice >> 8) % packet.second.size()] = static_cast<std::uint8_t>(dice >> 24);
            two.guest.hear(packet.second);
        }
        two.guest.play({}, 0.001f);
    }
    CHECK(std::isfinite(two.there.players()[1].feet().x) && std::isfinite(two.here.feet().x));
}

void the_guest_moves_at_once() {
    Two two(on_the_ground());
    for (int i = 0; i < 60; ++i) two.play({}, {});
    CHECK(two.guest.state() == Guest::State::Playing && two.here.players().size() == 2);
    CHECK(far(two.here.feet(), two.there.players()[1].feet()) < 0.01f && far(two.here.players()[0].feet(), two.there.feet()) < 0.01f);
    Controls walk;
    walk.advance = 1;
    walk.turn = 0.01f;
    const Vec3 before = two.here.feet(), before_there = two.there.players()[1].feet();
    for (int i = 0; i < 5; ++i) two.play({}, walk);
    CHECK(far(two.here.feet(), before) > 0.1f && far(two.there.players()[1].feet(), before_there) < 0.01f);  // the host does not know yet
    Vec3 last = two.here.feet();
    float jump = 0;
    for (int i = 0; i < 120; ++i) {
        two.play({}, walk);
        jump = std::max(jump, far(two.here.feet(), last));
        last = two.here.feet();
    }
    CHECK(jump < 0.15f);  // no jerk when the host tells where they are
    for (int i = 0; i < 40; ++i) two.play({}, {});
    CHECK(far(two.here.feet(), two.there.players()[1].feet()) < 0.02f);
    CHECK(std::abs(std::remainder(two.here.camera().yaw - two.there.players()[1].camera().yaw, 6.2832f)) < 0.001f);
}

void they_see_each_other_go_smoothly() {
    Two two(on_the_ground());
    for (int i = 0; i < 60; ++i) two.play({}, {});
    Controls walk;
    walk.advance = 1;
    for (int i = 0; i < 20; ++i) two.play(walk, {});
    Vec3 last = two.here.players()[0].feet();
    float shortest = 1, longest = 0;
    for (int i = 0; i < 50; ++i) {
        two.play(walk, {});
        const float step = far(two.here.players()[0].feet(), last);
        shortest = std::min(shortest, step), longest = std::max(longest, step);
        last = two.here.players()[0].feet();
    }
    CHECK(longest > 0.02f && longest < 0.35f);
    std::printf("  steps of the other player: %.3f to %.3f m\n", shortest, longest);
}

void nobody_is_faster_than_the_others() {
    Two two(on_the_ground(), 1, 1000);
    for (int i = 0; i < 60; ++i) two.play({}, {});
    Controls run;
    run.advance = run.turn = 1, run.turn = 0;
    // A computer that says it lives four seconds in each second.
    const Vec3 before = two.there.players()[1].feet();
    for (int i = 0; i < 60; ++i) {
        for (int k = 0; k < 3; ++k) two.guest.play(run, kFrame);
        two.play({}, run);
    }
    Two fair(on_the_ground(), 1, 1000);
    for (int i = 0; i < 60; ++i) fair.play({}, {});
    const Vec3 start = fair.there.players()[1].feet();
    for (int i = 0; i < 60; ++i) fair.play({}, run);
    CHECK(far(two.there.players()[1].feet(), before) < 1.8f * far(fair.there.players()[1].feet(), start) + 0.5f);
}

// The pictures of the host are slow: the guest still walks as fast, and both clocks stay together.
void a_slow_host_does_not_slow_the_guest() {
    Two two(on_the_ground(), 1, 1000);
    for (int i = 0; i < 60; ++i) two.play({}, {});
    Controls walk;
    walk.advance = 1;
    for (int i = 0; i < 90; ++i) {
        for (const auto& packet : two.to_host.receive()) two.host.hear(two.number, packet);
        if (i % 12 == 11) {
            two.host.play({}, 12 * kFrame);
            two.guest.hear(two.host.packets().at(two.number));
        }
        two.guest.play(walk, kFrame);
        two.to_host.send(two.guest.packet());
    }
    CHECK(far(two.here.feet(), two.there.players()[1].feet()) < 1.3f);  // what the host does not know yet
    CHECK(std::abs(two.here.elapsed() - two.there.elapsed()) < 0.35f);
}

void the_shots_of_the_guest_count() {
    Two two(on_the_ground());
    for (int i = 0; i < 60; ++i) two.play({}, {});
    Controls shoot;
    shoot.shoot = true;
    two.play({}, shoot);
    CHECK(two.here.shots() == 1 && two.there.players()[1].shots() == 0);  // heard at once
    std::size_t hits = 0;
    for (int i = 0; i < 60; ++i) {
        two.play({}, {});
        hits += two.here.hits().size();
    }
    CHECK(two.there.players()[1].shots() == 1 && two.here.shots() == 1);
    CHECK(hits > 0 && two.here.impacts().size() == 1 && two.there.impacts().size() == 1);
    CHECK(two.here.arsenal().rounds() == two.there.players()[1].arsenal().rounds());
}

void a_grenade_is_the_same_for_both() {
    Two two(on_the_ground());
    for (int i = 0; i < 60; ++i) two.play({}, {});
    Controls toss;
    toss.grenade = true;
    two.play({}, toss);
    CHECK(two.here.grenades().flying().size() == 1);
    std::size_t here = 0, there = 0;
    for (int i = 0; i < 240; ++i) {
        two.play({}, {});
        here += two.here.blasts().size(), there += two.there.blasts().size();
    }
    CHECK(here == 1 && there == 1 && two.here.grenades().left() == two.there.players()[1].grenades().left());
    CHECK(two.here.wreckage().count() == two.there.wreckage().count());
}

// Whole waves, both shooting at the hackers: the two computers show the same.
void they_fight_together() {
    Two two(on_the_ground(), 5, 11);
    const auto fight = [](const Game& game, int i) {
        Controls controls;
        const Hacker* closest = nullptr;
        for (const Hacker& hacker : game.mission()->hackers())
            if (hacker.alive() && (!closest || far(hacker.body.feet(), game.feet()) < far(closest->body.feet(), game.feet()))) closest = &hacker;
        if (!closest) return controls;
        const Camera eyes = game.camera();
        const Vec3 way = closest->body.feet() + Vec3{0, 1.2f, 0} - eyes.position;
        controls.turn = std::remainder(std::atan2(way.x, -way.z) - eyes.yaw, 6.2832f);
        controls.look_up = std::atan2(way.y, std::hypot(way.x, way.z)) - eyes.pitch;
        controls.shoot = i % 20 == 0;
        controls.advance = 0.4f;
        controls.reload = i % 400 == 0;
        controls.grenade = i % 900 == 899;
        return controls;
    };
    int differ = 0;
    std::size_t shots = 0;
    for (int i = 0; i < 60 * 100; ++i) {
        if (two.there.lost()) break;
        two.play(fight(two.there, i), fight(two.here, i + 7));
        for (const Player& player : two.there.players()) const_cast<Health&>(player.health()).heal();
        shots += two.here.gunfire().size();
        if (i > 60 && std::abs(two.here.mission()->hackers_left() - two.there.mission()->hackers_left()) > 2) ++differ;
    }
    CHECK(two.there.mission()->wave() >= 1 && differ < 30);
    Controls nothing;
    for (int i = 0; i < 30; ++i) two.play(nothing, nothing);
    CHECK(two.here.mission()->wave() == two.there.mission()->wave() && two.here.mission()->state() == two.there.mission()->state());
    CHECK(two.here.broken().size() == two.there.broken().size() && two.here.wreckage().count() == two.there.wreckage().count());
    CHECK(far(two.here.mission()->lolo().body().feet(), two.there.mission()->lolo().body().feet()) < 1.5f);
    std::printf("  wave %d, %zu things broken, %zu shots of hackers seen, largest packets: %zu bytes to the guest, %zu to the host\n", two.there.mission()->wave(), static_cast<std::size_t>(two.there.wreckage().count()), shots,
                two.to_guest.largest, two.to_host.largest);
}

// Each one hears the shots and the steps of the other, where they are.
void they_hear_each_other() {
    Two two(on_the_ground());
    for (int i = 0; i < 60; ++i) two.play({}, {});
    SoundDirector here, there;
    std::map<std::string, int> from_host, from_guest;
    for (int i = 0; i < 180; ++i) {
        Controls shoot, walk;
        shoot.shoot = i % 60 == 10;
        walk.advance = 1;
        two.play(i < 90 ? shoot : Controls(), i < 90 ? walk : shoot);
        for (const SoundCue& cue : here.listen(two.here, kFrame, false)) from_host[cue.name] += cue.place && far(*cue.place, two.there.feet()) < 2;
        for (const SoundCue& cue : there.listen(two.there, kFrame, false)) from_guest[cue.name] += cue.place && far(*cue.place, two.there.players()[1].feet()) < 2;
    }
    const std::string pistol = Arsenal::spec(WeaponKind::Pistol).sound;
    CHECK(from_host[pistol] == 2 && from_guest[pistol] == 1 && from_guest["step"] > 1);
}

void they_play_again_together() {
    Two two(on_the_ground());
    for (int i = 0; i < 60; ++i) two.play({}, {});
    for (const Player& player : two.there.players()) const_cast<Health&>(player.health()).hurt(1000, {});
    for (int i = 0; i < 60; ++i) two.play({}, {});
    CHECK(two.there.lost() && two.here.lost());
    Controls again;
    again.restart = true;
    two.play({}, again);
    for (int i = 0; i < 60; ++i) two.play({}, {});
    CHECK(!two.there.lost() && !two.here.lost() && two.here.health().left() == Health::kFull);
    CHECK(two.there.elapsed() < 1.1f && two.here.elapsed() < 1.3f);
    for (int i = 0; i < 60; ++i) two.play({}, again);
    CHECK(two.there.elapsed() > 1.5f);  // not in the middle of a game
}

void they_come_and_go() {
    Two two(on_the_ground());
    const int third = two.host.join();
    for (int i = 0; i < 40; ++i) two.play({}, {});
    CHECK(third == 2 && two.here.players().size() == 3);
    two.host.leave(third);
    for (int i = 0; i < 40; ++i) two.play({}, {});
    CHECK(two.here.players()[2].gone() && !two.here.players()[1].gone());
    CHECK(two.host.join() == third);
    for (int i = 0; i < 40; ++i) two.play({}, {});
    CHECK(!two.here.players()[2].gone());
    two.host.leave(third);
    const_cast<Health&>(two.there.health()).hurt(1000, {});
    const_cast<Health&>(two.there.players()[1].health()).hurt(1000, {});
    two.play({}, {});
    CHECK(two.there.lost());  // who is gone does not count
}

void another_map_or_silence_is_told() {
    Level other = on_the_ground();
    Game there(on_the_ground()), here((other.fingerprint ^= 1, other));
    Host host(there);
    const int number = host.join();
    Guest guest(here);
    host.play({}, kFrame);
    guest.hear(host.packets().at(number));
    guest.play({}, kFrame);
    CHECK(guest.state() == Guest::State::OtherVersion);

    Two two(on_the_ground());
    CHECK(two.guest.state() == Guest::State::Waiting);
    for (int i = 0; i < 60; ++i) two.play({}, {});
    for (int i = 0; i < 300; ++i) two.guest.play({}, kFrame);
    CHECK(two.guest.state() == Guest::State::Silent);
    for (int i = 0; i < 30; ++i) two.play({}, {});
    CHECK(two.guest.state() == Guest::State::Playing);
}

}  // namespace

void network_tests() {
    bytes_come_back_the_same();
    wrong_bytes_are_refused();
    the_guest_moves_at_once();
    they_see_each_other_go_smoothly();
    nobody_is_faster_than_the_others();
    a_slow_host_does_not_slow_the_guest();
    the_shots_of_the_guest_count();
    a_grenade_is_the_same_for_both();
    they_fight_together();
    they_hear_each_other();
    they_play_again_together();
    they_come_and_go();
    another_map_or_silence_is_told();
}

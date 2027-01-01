// What breaks in the building.

#include <algorithm>
#include <cmath>
#include <map>

#include "game/blood.h"
#include "game/debris.h"
#include "game/sound_director.h"
#include "support.h"
#include "tests.h"

namespace {

using Kind = Fragile::Kind;
using State = Wreckage::State;

std::size_t first_of(Kind kind, const Level& level) {
    for (std::size_t i = 0; i < level.fragiles.size(); ++i)
        if (level.fragiles[i].kind == kind) return i;
    CHECK(!"there is one in the map");
    return 0;
}

void building_is_full_of_them() {
    const Level& level = meylan();
    std::map<Kind, int> count;
    for (const Fragile& fragile : level.fragiles) {
        ++count[fragile.kind];
        CHECK(!fragile.blocks.empty() || !fragile.decor.empty());
        for (std::size_t block : fragile.blocks) CHECK(!level.boxes[block].glass && fragile.away((level.boxes[block].min + level.boxes[block].max) * 0.5f) == 0);
    }
    for (int kind = 0; kind < static_cast<int>(Kind::Count); ++kind) CHECK(count[static_cast<Kind>(kind)] > 0);
    CHECK(count[Kind::Screen] > 80 && count[Kind::Lamp] > 200 && count[Kind::Chair] > 190 && count[Kind::Desk] > 90 && count[Kind::Plant] >= 51 && count[Kind::Cup] > 60 && count[Kind::Gadget] > 12 && count[Kind::Extinguisher] > 10);
}

void each_one_breaks_in_its_own_way() {
    const Level& level = meylan();
    Wreckage wreckage(level);
    const std::size_t screen = first_of(Kind::Screen, level), chair = first_of(Kind::Chair, level);
    wreckage.hit(level, level.boxes[level.fragiles[screen].blocks[0]], 14, {1, 0, 0});
    CHECK(wreckage.state(screen) == State::Dark && wreckage.news().size() == 1 && wreckage.count() == 1);
    wreckage.forget_news();
    wreckage.hurt(level, screen, 500, {1, 0, 0});  // nothing more to break
    CHECK(wreckage.news().empty() && wreckage.count() == 1);
    wreckage.hurt(level, chair, 50, {1, 0, 0});
    CHECK(wreckage.state(chair) == State::Whole);
    wreckage.hurt(level, chair, 50, {1, 0, 0});
    CHECK(wreckage.state(chair) == State::Gone);
    wreckage.restart(level);
    CHECK(wreckage.state(chair) == State::Whole && wreckage.count() == 0);
}

// A screen on a desk does not stay in the air.
void what_is_on_a_desk_falls_with_it() {
    const Level& level = meylan();
    int carried = 0;
    for (std::size_t i = 0; i < level.fragiles.size(); ++i) {
        if (level.fragiles[i].kind != Kind::Desk) continue;
        Wreckage wreckage(level);
        wreckage.hurt(level, i, 1000, {0, 1, 0});
        const Box& desk = level.fragiles[i].room;
        for (std::size_t other = 0; other < level.fragiles.size(); ++other) {
            const Fragile& one = level.fragiles[other];
            const Vec3 middle = one.middle();
            const bool above = one.kind != Kind::Chair && one.kind != Kind::Poster && one.room.min.y > desk.max.y - 0.03f && one.room.min.y < desk.max.y + 0.05f &&
                               middle.x > desk.min.x && middle.x < desk.max.x && middle.z > desk.min.z && middle.z < desk.max.z;
            if (!above) continue;
            CHECK(wreckage.state(other) == State::Gone);
            ++carried;
        }
    }
    CHECK(carried > 100);
}

// Shoots at a chair from two metres, with the pistol.
void shots_break_things_for_good() {
    const Level& whole = meylan();
    Level level = whole;
    level.player_drop = 0;
    for (const Fragile& fragile : whole.fragiles) {
        if (fragile.kind != Kind::Chair) continue;
        const Vec3 middle = fragile.middle();
        for (float yaw : {0.0f, 1.5708f, 3.1416f, 4.7124f}) {
            level.player_start = Vec3{middle.x, fragile.room.min.y + 0.01f, middle.z} - Camera{{}, yaw, 0}.forward() * 1.8f;
            level.player_yaw = yaw;
            Game game(level);
            const auto free = [&](Vec3 at) { return std::none_of(whole.boxes.begin(), whole.boxes.end(), [&](const Box& box) { return box.overlaps(at - Vec3{0.35f, 0, 0.35f}, at + Vec3{0.35f, 1.8f, 0.35f}); }); };
            if (!free(level.player_start)) continue;
            const std::size_t solids = game.solids().size();
            Debris debris;
            Controls aim;
            aim.look_up = std::atan2(middle.y - 1.66f - fragile.room.min.y, 1.8f);
            game.update(aim, kStep);
            SoundDirector sounds;
            bool crash = false;
            for (int i = 0; i < 90; ++i) {
                Controls controls;
                controls.shoot = i % 30 == 5;
                game.update(controls, kStep);
                debris.follow(game, kStep);
                for (const SoundCue& cue : sounds.listen(game, kStep, false)) crash = crash || cue.name == "crash";
            }
            const std::size_t what = static_cast<std::size_t>(&fragile - whole.fragiles.data());
            if (game.wreckage().state(what) != State::Gone) continue;  // something was before it
            CHECK(game.solids().size() == solids - fragile.blocks.size() && crash);
            CHECK(std::any_of(debris.pieces().begin(), debris.pieces().end(), [](const Debris::Piece& piece) { return piece.look == Debris::Look::Plank; }));
            for (const Hit& mark : game.impacts()) CHECK(fragile.away(mark.place) > 0);
            Controls again;
            again.restart = true;
            game.update(again, kStep);
            CHECK(game.solids().size() == solids && game.wreckage().count() == 0);
            return;
        }
    }
    CHECK(!"a chair that can be shot");
}

// One in the middle of the largest open space: it breaks a lot, but not on the other floor.
void grenades_wreck_the_room() {
    const Level& whole = meylan();
    Level level = whole;
    level.player_drop = 0;
    const Fragile* best = nullptr;
    int most = 0;
    for (const Fragile& one : whole.fragiles) {
        if (one.kind != Kind::Desk) continue;
        int near = 0;
        for (const Fragile& other : whole.fragiles) near += other.away(one.middle()) < 3;
        if (near > most) most = near, best = &one;
    }
    for (float yaw = 0; yaw < 6; yaw += 0.7f) {
        level.player_start = Vec3{best->middle().x, best->room.min.y + 0.01f, best->middle().z} - Camera{{}, yaw, 0}.forward() * 4.0f;
        level.player_yaw = yaw;
        Game game(level);
        Controls toss;
        toss.grenade = true;
        game.update(toss, kStep);
        Debris debris;
        std::size_t pieces = 0;
        for (float t = 0; t < 5; t += kStep) {
            game.update({}, kStep);
            debris.follow(game, kStep);
            pieces = std::max(pieces, debris.pieces().size());
        }
        if (game.wreckage().count() < 12) continue;  // it rolled away
        std::map<Kind, int> broken;
        for (std::size_t i = 0; i < whole.fragiles.size(); ++i) {
            if (game.wreckage().state(i) == State::Whole) continue;
            ++broken[whole.fragiles[i].kind];
            CHECK(std::abs(whole.fragiles[i].middle().y - level.player_start.y) < 3.2f);
        }
        CHECK(broken[Kind::Chair] + broken[Kind::Desk] > 2 && pieces > 300 && pieces <= 1300);
        return;
    }
    CHECK(!"a grenade that breaks a lot");
}

}  // namespace

void wreckage_tests() {
    building_is_full_of_them();
    each_one_breaks_in_its_own_way();
    what_is_on_a_desk_falls_with_it();
    shots_break_things_for_good();
    grenades_wreck_the_room();
}

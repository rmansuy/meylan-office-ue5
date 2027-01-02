// Moving, shooting, landing.

#include <algorithm>
#include <cmath>

#include "game/game.h"
#include "support.h"
#include "tests.h"

namespace {

bool inside(const Box& box, Vec3 p) {
    for (int axis = 0; axis < 3; ++axis)
        if (p[axis] <= box.min[axis] || p[axis] >= box.max[axis]) return false;
    return true;
}

void ray_meets_box() {
    const Box box{{-1, -1, -5}, {1, 1, -4}, {}};
    CHECK(box.hit_by_ray({}, {0, 0, -1}) == 4.0f);
    CHECK(!box.hit_by_ray({}, {0, 0, 1}));   // behind
    CHECK(!box.hit_by_ray({3, 0, 0}, {0, 0, -1}));  // beside
}

void player_stands_and_jumps() {
    Game game(office());
    play(game, {}, 1);
    CHECK(game.on_ground());
    CHECK(std::abs(game.feet().y) < 0.01f);

    Controls jump;
    jump.jump = true;
    game.update(jump, kStep);
    play(game, {}, 0.3f);
    CHECK(game.feet().y > 0.5f);
    play(game, {}, 1);
    CHECK(game.on_ground());
}

// Running and jumping in every direction must never lead into or out of the walls.
void player_stays_in_the_office() {
    for (int i = 0; i < 32; ++i) {
        Game game(office());
        Controls turn;
        turn.turn = static_cast<float>(i) * 0.2f;
        game.update(turn, kStep);
        Controls run;
        run.advance = 1;
        run.run = run.jump = true;
        run.turn = 0.002f * static_cast<float>(i % 5);
        for (int frame = 0; frame < 1200; ++frame) {
            game.update(run, i % 2 ? kStep : 1.0f);  // also with very slow frames
            const Vec3 p = game.feet();
            CHECK(std::abs(p.x) < 12 && std::abs(p.z) < 8 && p.y > -0.01f && p.y < 3);
            for (const Box& box : game.level().boxes) CHECK(!inside(box, p + Vec3{0, 0.9f, 0}));
        }
    }
}

// Up the east stairs of the real building, one storey higher.
void player_climbs_the_stairs(float from) {
    const float kStorey = 3.25f;
    Level level = Level::load("Content/Data/meylan.map");
    level.player_start = {5.6f, from, -0.7f};  // in front of the first flight, looking east
    level.player_yaw = 1.5708f;
    level.player_drop = 0;
    Game game(level);
    play(game, {}, 0.2f);

    Controls walk;
    walk.advance = 1;
    play(game, walk, 1.6f);
    CHECK(std::abs(game.feet().y - from - kStorey / 2) < 0.05f);  // on the landing

    Controls right;
    right.strafe = 1;
    play(game, right, 0.6f);
    Controls back;
    back.advance = -1;
    play(game, back, 1.6f);
    CHECK(std::abs(game.feet().y - from - kStorey) < 0.05f);
    CHECK(game.on_ground());
}

// A desk is too high to be climbed without jumping.
void player_does_not_climb_furniture() {
    Level level;
    level.boxes = {{{-9, -1, -9}, {9, 0, 9}, {}}, {{-9, 0, -3}, {9, 0.7f, -2}, {}}};
    Game game(level);
    Controls walk;
    walk.advance = 1;
    play(game, walk, 2);
    CHECK(game.feet().y < 0.01f);
    CHECK(game.feet().z > -2);
}

void aim(Game& game, Vec3 at) {
    const Camera eyes = game.camera();
    const Vec3 d = at - eyes.position;
    Controls c;
    c.turn = std::atan2(d.x, -d.z) - eyes.yaw;
    c.look_up = std::atan2(d.y, std::hypot(d.x, d.z)) - eyes.pitch;
    game.update(c, 0);
}

void shots_leave_a_mark() {
    Game game(office());
    play(game, {}, 1);
    Controls shoot;
    shoot.shoot = true;

    aim(game, {1.5f, 1.5f, 8});  // the wall behind
    game.update(shoot, kStep);
    CHECK(game.impacts().size() == 1);
    game.update(shoot, kStep);  // too early for a second shot
    CHECK(game.impacts().size() == 1);

    Controls restart;
    restart.restart = true;
    game.update(restart, kStep);
    CHECK(game.impacts().empty());
}

void weapon_moves_with_the_player() {
    WeaponMotion still;
    for (int i = 0; i < 60; ++i) still.update(0, 0, 0, kStep);
    CHECK(still.swing_x() == 0 && still.swing_y() == 0 && still.late_turn() == 0);

    WeaponMotion walking;
    float left = 0, right = 0;
    for (int i = 0; i < 240; ++i) {
        walking.update(0, 0, 4, kStep);
        left = std::min(left, walking.swing_x());
        right = std::max(right, walking.swing_x());
        CHECK(walking.swing_y() <= 0);
    }
    CHECK(left < -0.009f && right > 0.009f && right < 0.013f);

    // Late behind a turn, never too much, then back in place.
    WeaponMotion turning;
    turning.update(0.05f, 0, 0, kStep);
    CHECK(turning.late_turn() > 0.02f);
    turning.update(3, -3, 0, kStep);
    CHECK(turning.late_turn() < 0.1f && turning.late_look() > -0.1f);
    for (int i = 0; i < 60; ++i) turning.update(0, 0, 0, kStep);
    CHECK(std::abs(turning.late_turn()) < 0.001f);
}

// Down from the helicopter while the hackers get out of the truck, then on foot into the building.
void player_lands_and_enters() {
    Game game(meylan());
    CHECK(game.arrival().phase() == Arrival::Phase::Aboard && game.feet().y > 40);
    float seconds = 0;
    while (game.arrival().flying() && seconds < 60) {
        game.update({}, kStep);
        seconds += kStep;
    }
    CHECK(seconds > 10 && seconds < 25);
    CHECK(!game.mission()->hackers().empty());  // seen from the air
    const Vec3 off = game.feet() - meylan().player_start;
    CHECK(std::hypot(off.x, off.z) < 1 && game.on_ground());

    Controls faster;
    faster.run = true;
    Game hurried(meylan());
    float shorter = 0;
    for (; hurried.arrival().flying() && shorter < 60; shorter += kStep) hurried.update(faster, kStep);
    CHECK(shorter < seconds - 3);

    // Through the entrance, over the step.
    Level level = meylan();
    level.player_drop = 0;
    level.player_start = {7.7f, -0.23f, -12.6f};
    level.player_yaw = 3.14159f;  // south
    Game visitor(level);
    Controls walk;
    walk.advance = 1;
    play(visitor, walk, 1.2f);
    CHECK(visitor.feet().z > -9 && visitor.feet().y >= 0);

    // Through the emergency exit, then up the west stairs to the 1st floor.
    level.player_start = {-12.6f, -0.23f, -4};
    Game guest(level);
    play(guest, walk, 1.0f);
    CHECK(guest.feet().z > -1.2f && guest.feet().z < 0.9f && std::abs(guest.feet().y) < 0.05f);
    level.player_start = {-12.6f, 0.02f, -1.17f};
    level.player_yaw = 1.5f * 3.14159f;  // west
    Game climber(level);
    play(climber, walk, 1.6f);
    CHECK(std::abs(climber.feet().y - 1.625f) < 0.05f);  // on the landing
    Controls left, back;
    left.strafe = -1;
    back.advance = -1;
    play(climber, left, 0.8f);
    play(climber, back, 1.6f);
    CHECK(std::abs(climber.feet().y - 3.25f) < 0.05f && climber.feet().x > -13.4f);
    level.player_yaw = 3.14159f;

    // The car park is open: from the street, along the lane of the cars, to the other side of the building.
    level.player_start = {-7.5f, -0.23f, -15};
    Game driver(level);
    Controls run;
    run.advance = 1;
    run.run = true;
    play(driver, run, 3.5f);
    const Vec3 under = driver.feet();
    CHECK(under.z > -4 && under.z < 7 && std::abs(under.y + 0.25f) < 0.05f);
    CHECK(std::any_of(level.boxes.begin(), level.boxes.end(), [&](const Box& box) {
        return box.min.y > under.y + 3 && box.min.y < under.y + 3.5f && box.min.x < under.x && box.max.x > under.x && box.min.z < under.z && box.max.z > under.z;
    }));

    // Nobody leaves the surroundings.
    for (int i = 0; i < 8; ++i) {
        Game runner(level);
        Controls run;
        run.advance = 1;
        run.run = true;
        run.turn = static_cast<float>(i) * 0.785f;
        runner.update(run, kStep);
        run.turn = 0;
        play(runner, run, 15);
        CHECK(std::abs(runner.feet().x) < 34 && std::abs(runner.feet().z) < 40 && runner.feet().y > -0.5f);
    }
}

}  // namespace

void player_tests() {
    ray_meets_box();
    player_stands_and_jumps();
    player_stays_in_the_office();
    player_climbs_the_stairs(0);      // from the hall to the 1st floor
    player_climbs_the_stairs(3.25f);  // to the 2nd one
    player_does_not_climb_furniture();
    shots_leave_a_mark();
    weapon_moves_with_the_player();
    player_lands_and_enters();
}

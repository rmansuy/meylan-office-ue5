// What is drawn: matrices, weapon, heads, vehicles.

#include <cmath>

#include "core/mat4.h"
#include "game/game.h"
#include "looks/character_model.h"
#include "looks/vehicle_model.h"
#include "looks/weapon_model.h"
#include "support.h"
#include "tests.h"

namespace {

bool close(Vec3 a, Vec3 b) { return dot(a - b, a - b) < 1e-6f; }

Vec3 moved(const Mat4& m, Vec3 p) {
    Vec3 out;
    for (int i = 0; i < 3; ++i) {
        const auto row = static_cast<std::size_t>(i);
        out[i] = m.m[row] * p.x + m.m[4 + row] * p.y + m.m[8 + row] * p.z + m.m[12 + row];
    }
    return out;
}

void matrices_move_points() {
    constexpr float kQuarter = 1.5707963f;
    CHECK(close(moved(translation({1, 2, 3}), {1, 1, 1}), {2, 3, 4}));
    CHECK(close(moved(scaling(2, 3, 4), {1, 1, 1}), {2, 3, 4}));
    CHECK(close(moved(rotation_y(kQuarter), {0, 0, -1}), {1, 0, 0}));  // to the right
    CHECK(close(moved(rotation_x(kQuarter), {0, 1, 0}), {0, 0, 1}));
    // The one on the right is applied first.
    CHECK(close(moved(translation({1, 0, 0}) * scaling(2, 2, 2), {1, 0, 0}), {3, 0, 0}));

    const Camera camera{{4, 5, 6}, 0.7f, 0.3f};
    CHECK(std::abs(dot(camera.up(), camera.forward())) < 1e-5f && std::abs(dot(camera.up(), camera.right())) < 1e-5f);
    const Vec3 seen = moved(camera.view(), camera.position + camera.forward() * 2);
    CHECK(std::abs(seen.x) < 1e-4f && std::abs(seen.y) < 1e-4f && std::abs(seen.z + 2) < 1e-4f);
}

void looks_follow_the_game() {
    Game game(office());
    game.update({}, kStep);
    const WeaponModel quiet(game);
    CHECK(quiet.flash() == 0 && quiet.slide_back() == 0);
    const Vec3 rest = WeaponModel::rest(WeaponKind::Pistol);
    const auto now = [&](const WeaponModel& model) {
        const Mat4 at = model.moved() * translation(rest);
        return Vec3{at.m[12], at.m[13], at.m[14]};
    };
    CHECK(dot(now(quiet) - rest, now(quiet) - rest) < 1e-6f);
    Controls shoot;
    shoot.shoot = true;
    game.update(shoot, kStep);
    const WeaponModel shot(game);
    CHECK(shot.flash() > 0 && shot.slide_back() > 0.5f);
    CHECK(now(shot).z > rest.z + 0.03f && now(shot).y > rest.y);  // backwards and up

    CHECK(CharacterModel::lolo().face() && !CharacterModel::lolo().boxes().empty());
    CHECK(CharacterModel::place(Lolo(), true).m[13] > CharacterModel::place(Lolo(), false).m[13] + 1);  // on a shoulder
    CHECK(!CharacterModel::hacker().face() && !CharacterModel::hacker().boxes().empty());

    const Mission mission(meylan());
    CHECK(!VehicleModel::truck(mission.truck()).parts().empty());
    const Arrival arrival({0, 0, 0}, 0, 30);
    CHECK(!VehicleModel::helicopter(arrival).parts().empty());
    CHECK(VehicleModel::parachute(Arrival(), {}).parts().empty());  // on the ground
}

}  // namespace

void looks_tests() {
    matrices_move_points();
    looks_follow_the_game();
}

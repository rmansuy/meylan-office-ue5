// What is drawn: matrices, weapon, heads, vehicles.

#include <cmath>
#include <filesystem>
#include <string>

#include "core/mat4.h"
#include "game/game.h"
#include "looks/character_model.h"
#include "looks/helicopter_model.h"
#include "looks/hull.h"
#include "looks/parachute_model.h"
#include "looks/sculpture.h"
#include "looks/truck_model.h"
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

// Nobody is hit by a truck that is not seen there, nor goes through the one that is.
void truck_stays_in_its_room(const Truck& truck) {
    const TruckModel model(truck);
    const Vec3 size = Truck::kSize;
    for (const TruckModel::Part& part : model.parts())
        for (const Box& box : part.boxes) CHECK(box.max.x < size.x / 2 + 0.01f && box.min.x > -size.x / 2 - 0.01f && box.max.z < size.z / 2 && box.min.z > -size.z / 2 && box.max.y < size.y);
    const TruckModel away{Truck()};  // before the first wave
    CHECK(away.meshes().empty() && away.parts().empty());
    CHECK(model.meshes().size() == 7);  // the body, two doors and four wheels
    for (const MeshPart& part : model.meshes()) CHECK(std::filesystem::exists("Content/" + std::string(part.mesh) + ".uasset"));
}

// The player stands on the right skid, with nothing in front of the eyes.
void helicopter_leaves_room_for_the_player(const Arrival& arrival) {
    const HelicopterModel model(arrival);
    CHECK(model.parts().size() == 7);
    const Vec3 feet = arrival.seat() - arrival.helicopter();
    std::size_t corners = 0;
    float skid = 9;
    for (const ModelVertex& v : *model.parts()[1].triangles) {
        ++corners;
        CHECK(std::abs(dot(v.normal, v.normal) - 1) < 0.01f);
        CHECK(std::abs(v.position.x) < 1.4f && v.position.y > -1.4f && v.position.y < 1.7f);
        CHECK(v.position.y < -0.85f || v.position.x < feet.x - 0.4f);
        skid = std::min(skid, std::hypot(v.position.x - feet.x, v.position.y - feet.y));
    }
    CHECK(corners > 5000 && skid < 0.25f);
    CHECK(model.parts()[2].triangles == model.parts()[3].triangles);  // three times the same blade
}

void hulls_are_smooth() {
    const Hull hull({{0, 0, 0.1f, 0.1f}, {1, 0.5f, 1, 2}, {2, 0, 0.5f, 0.5f}});
    CHECK(hull.begin() == 0 && hull.end() == 2);
    CHECK(std::abs(hull.skin(1, 0).x - 1) < 0.001f && std::abs(hull.skin(1, 1.5708f).y - 2.5f) < 0.001f);
    for (float along = 0.1f; along < 2; along += 0.1f)
        for (float angle = 0; angle < 6.28f; angle += 0.3f) {
            const Vec3 at = hull.skin(along, angle), out = hull.out(along, angle);
            CHECK(std::abs(at.x) <= 1.001f && std::abs(dot(out, out) - 1) < 0.01f);
            CHECK(out.x * at.x > -0.01f);  // outwards
        }
}

// An outline with a hole for a wheel is filled everywhere else, and round corners stay between their neighbours.
void sculptures_are_closed() {
    std::vector<Sculpture::Point> outline{{-1, 0}, {-1, 1}, {1, 1}, {1, 0}};
    for (const auto& p : Sculpture::arch({0, 0}, 0.5f, true)) outline.push_back(p);
    Sculpture shape;
    shape.extrude(outline, 0.4f, 0, 0.01f, {});
    float area = 0;
    Vec3 sum;
    for (std::size_t i = 0; i + 2 < shape.triangles().size(); i += 3) {
        const auto* v = &shape.triangles()[i];
        const Vec3 way = cross(v[1].position - v[0].position, v[2].position - v[0].position) * 0.5f;
        sum = sum + way;
        if (v[0].normal.x > 0.99f && v[1].normal.x > 0.99f && v[2].normal.x > 0.99f) area += way.x;
    }
    CHECK(std::abs(area - (2 - 3.14f * 0.25f / 2)) < 0.08f);
    CHECK(dot(sum, sum) < 1e-4f);  // no hole

    const auto round = Sculpture::rounded({{-1, 0}, {-1, 1}, {1, 1}, {1, 0}}, 1, 0.2f);
    CHECK(round.size() > 6);
    for (const auto& p : round) CHECK(p.along >= -1 && p.along <= 1 && p.up >= 0 && p.up <= 1);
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

    CHECK(CharacterModel::lolo().head() && !CharacterModel::lolo().head()->empty());
    for (const HeadModel::Corner& corner : HeadModel::triangles()) {
        CHECK(corner.u > 0 && corner.u < 1 && corner.v > 0 && corner.v < 1 && std::abs(dot(corner.normal, corner.normal) - 1) < 0.01f);
        CHECK(corner.position.y > 1.47f && corner.position.y < 1.86f && std::abs(corner.position.x) < 0.15f && std::abs(corner.position.z) < 0.18f);
    }
    CHECK(HeadModel::skin(0.576f, 0.16f).z < HeadModel::skin(0.576f, -0.35f).z - 0.02f);  // the nose comes out
    CHECK(CharacterModel::place(Lolo(), true).m[13] > CharacterModel::place(Lolo(), false).m[13] + 1);  // on a shoulder
    CHECK(!CharacterModel::hacker(HackerKind::Regular).head() && !CharacterModel::hacker(HackerKind::Regular).boxes().empty());

    Mission mission(meylan());
    while (mission.truck().state() == Truck::State::Away) mission.update(1.0f / 60);
    truck_stays_in_its_room(mission.truck());
    const Arrival arrival({0, 0, 0}, 0, 30);
    helicopter_leaves_room_for_the_player(arrival);
    CHECK(ParachuteModel(Arrival(), {}).parts().empty());  // on the ground
}

}  // namespace

void looks_tests() {
    matrices_move_points();
    looks_follow_the_game();
    sculptures_are_closed();
    hulls_are_smooth();
}

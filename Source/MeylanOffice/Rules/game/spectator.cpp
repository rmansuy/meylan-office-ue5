#include "game/spectator.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace {

constexpr float kGlides = 16.0f;  // the higher, the closer to the last news of a guest
constexpr float kJumps = 3.0f;    // metres: farther, they came back somewhere else
constexpr float kBack = 2.6f, kAbove = 0.5f, kFromWall = 0.2f;  // metres, from behind
constexpr float kFlies = 6.0f, kFaster = 3.0f;  // metres each second, and times that
constexpr float kSteepest = 1.5f;  // radians
constexpr float kRoom = 9.0f;      // metres: farther, a name is the one of another room
constexpr float kStorey = 1.6f;    // metres
constexpr float kChest = 1.2f;
constexpr float kFloor = 3.3f;     // metres, from one to the next

float turn_between(float from, float to) { return std::remainder(to - from, 2 * std::numbers::pi_v<float>); }

// How far something solid is, up to a distance.
float free_way(const std::vector<Box>& solids, Vec3 from, Vec3 direction, float most) {
    for (const Box& box : solids)
        if (const auto far = box.hit_by_ray(from, direction); far && *far < most) most = *far;
    return most;
}

}  // namespace

void Spectator::follow(Game& game, const Orders& orders, float dt) {
    const auto& players = game.players();
    const int count = static_cast<int>(players.size());
    const auto here = [&](int player) { return player >= 0 && player < count && !players[static_cast<std::size_t>(player)].gone(); };
    const int before = static_cast<int>(&game.me() - players.data());
    int now = before;
    if (orders.player && here(*orders.player)) now = *orders.player;
    const int step = orders.next < 0 ? -1 : 1;
    if (orders.next != 0 || !here(now))
        for (int i = 1; i <= count; ++i)
            if (const int other = (((now + step * i) % count) + count) % count; here(other)) {
                now = other;
                break;
            }
    if (orders.change_view) view_ = static_cast<View>((static_cast<int>(view_) + 1) % static_cast<int>(View::Count));
    if (now != before || orders.change_view || !sees_) jumps_ = view_ != View::Free;
    sees_ = here(now);
    if (!sees_) return;
    game.watch(static_cast<std::size_t>(now));
    if (view_ != View::Free) return look(game, dt);
    const Controls& fly = orders.fly;
    camera_.yaw += fly.turn;
    camera_.pitch = std::clamp(camera_.pitch + fly.look_up, -kSteepest, kSteepest);
    camera_.position = camera_.position + (camera_.forward() * fly.advance + camera_.right() * fly.strafe) * (kFlies * (fly.run ? kFaster : 1) * dt);
}

void Spectator::look(const Game& game, float dt) {
    const Camera eyes = game.camera();
    const Vec3 way = eyes.position - camera_.position;
    Camera wanted = eyes;
    if (view_ == View::Behind) {
        const Vec3 back = normalize(eyes.forward() * -kBack + Vec3{0, kAbove, 0});
        wanted.position = eyes.position + back * std::max(0.0f, free_way(game.solids(), eyes.position, back, kBack) - kFromWall);
    }
    // What the guests do comes by packets: between two of them, the picture glides.
    const float part = jumps_ || dot(way, way) > (kJumps + kBack) * (kJumps + kBack) ? 1 : 1 - std::exp(-kGlides * dt);
    camera_.position = camera_.position + (wanted.position - camera_.position) * part;
    camera_.yaw += turn_between(camera_.yaw, wanted.yaw) * part;
    camera_.pitch += (wanted.pitch - camera_.pitch) * part;
    jumps_ = false;
}

std::string Spectator::place(const Game& game, const Player& player) {
    if (player.aloft()) return "IN THE HELICOPTER";
    if (player.arrival().flying()) return "IN THE AIR";
    const Vec3 chest = player.feet() + Vec3{0, kChest, 0};
    if (free_way(game.solids(), chest, {0, 1, 0}, 100) >= 100) return "OUTSIDE";
    std::vector<std::pair<float, const Label*>> names;
    for (const Label& label : game.level().labels) {
        const Vec3 way = label.position - player.feet();
        if (std::abs(way.y) < kStorey && std::hypot(way.x, way.z) < kRoom) names.emplace_back(std::hypot(way.x, way.z), &label);
    }
    std::sort(names.begin(), names.end());
    for (const auto& [far, label] : names) {
        const Vec3 way = label->position + Vec3{0, kChest, 0} - chest;
        const float whole = std::sqrt(dot(way, way));
        if (whole > 0.1f && free_way(game.solids(), chest, way * (1 / whole), whole) < whole) continue;  // behind a wall
        std::string name = label->text;
        std::replace(name.begin(), name.end(), '\n', ' ');
        return name;
    }
    const long floor = std::lround((player.feet().y - game.level().player_start.y) / kFloor);
    return floor == 0 ? "GROUND FLOOR" : "FLOOR " + std::to_string(floor);
}

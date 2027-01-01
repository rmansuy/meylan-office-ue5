#include "game/blood.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr std::size_t kMost = 170;    // the oldest ones go first
constexpr float kFarthest = 5.0f;     // metres: drops do not fly further
constexpr float kSpread = 0.12f;      // seconds for a stain
constexpr float kPoolSpread = 9.0f;   // and for a pool
constexpr float kRunning = 6.0f;      // seconds to run down a wall
constexpr float kChest = 1.2f, kNeck = 1.5f;
constexpr float kLying = 0.6f;        // metres behind the feet: the middle of a body on the floor

}  // namespace

float Blood::Stain::shown() const {
    const float part = std::min(1.0f, (age + 0.02f) / (pool ? kPoolSpread : kSpread));
    return size * (pool ? 0.15f + 0.85f * std::sqrt(part) : 0.4f + 0.6f * part);
}

float Blood::Stain::run() const { return pool || std::abs(out.y) > 0.5f ? 0 : std::sqrt(std::min(1.0f, age / kRunning)); }

void Blood::add(const Stain& stain) {
    if (stains_.size() == kMost) stains_.erase(stains_.begin());
    stains_.push_back(stain);
}

void Blood::spray(const Game& game, Vec3 from, Vec3 way, float aside, int drops, float smallest, float largest) {
    for (; drops > 0; --drops) {
        const Vec3 any{dice_.between(-1, 1), dice_.between(-1, 1), dice_.between(-1, 1)};
        const Vec3 direction = normalize(way + any * aside + Vec3{0, 0.001f, 0});
        const Box* wall = nullptr;
        float far = kFarthest;
        for (const Box& box : game.solids()) {
            if (box.glass) continue;  // it breaks
            const auto distance = box.hit_by_ray(from, direction);
            if (!distance || *distance <= 0 || *distance >= far) continue;
            far = *distance;
            wall = &box;
        }
        if (!wall) continue;
        const Vec3 place = from + direction * far;
        add({place, Hit::on(*wall, place, direction).out, dice_.between(smallest, largest), dice_.between(0, 1)});
    }
}

void Blood::follow(const Game& game, float dt) {
    if (game.elapsed() < elapsed_) {  // a new game
        stains_.clear();
        health_.clear();
    }
    elapsed_ = game.elapsed();
    for (Stain& stain : stains_) stain.age += dt;
    for (const Wreckage::Break& one : game.wreckage().news()) {
        if (game.wreckage().state(one.what) != Wreckage::State::Gone) continue;
        const Box& room = game.level().fragiles[one.what].room;
        const Vec3 edge{0.03f, 0.03f, 0.03f};
        std::erase_if(stains_, [&](const Stain& stain) { return stain.place.y > room.min.y + 0.05f && room.overlaps(stain.place - edge, stain.place + edge); });
    }
    if (!game.mission()) return;

    std::map<int, int> now;
    for (const Hacker& hacker : game.mission()->hackers()) {
        now[hacker.number] = hacker.health;
        const auto before = health_.find(hacker.number);
        const int lost = (before == health_.end() ? hacker.spec().health : before->second) - hacker.health;
        if (lost <= 0) continue;
        const Vec3 feet = hacker.body.feet();
        auto shot = game.hits().end();  // the closest one: a grenade hurts several of them
        const auto away = [&](const Hit& hit) { const Vec3 way = hit.place - feet; return way.x * way.x + way.z * way.z; };
        for (auto hit = game.hits().begin(); hit != game.hits().end(); ++hit)
            if (hit->kind == HitKind::Hacker && (shot == game.hits().end() || away(*hit) < away(*shot))) shot = hit;
        const float size = hacker.spec().size;
        Vec3 way = shot != game.hits().end() ? shot->direction : feet - game.mission()->lolo().body().feet();  // or a blow of Lolo
        way = normalize(way + Vec3{0, 0.001f, 0});
        const Vec3 wound = shot != game.hits().end() ? Vec3{feet.x, shot->place.y, feet.z} : feet + Vec3{0, kChest * size, 0};
        spray(game, wound, way, 0.35f, std::clamp(lost / 18, 1, 5), 0.22f, 0.50f);  // behind them
        spray(game, wound, {0, -1, 0}, 0.6f, 2, 0.10f, 0.28f);
        if (hacker.alive()) continue;
        spray(game, wound, way, 0.8f, 6, 0.45f, 0.95f);
        spray(game, wound, {0, -0.2f, 0}, 1, 6, 0.20f, 0.60f);  // all around
        if (hacker.headless) spray(game, feet + Vec3{0, kNeck * size, 0}, {0, 1, 0}, 0.5f, 5, 0.35f, 0.80f);  // up to the ceiling
        const Vec3 flat = normalize(Vec3{way.x, 0, way.z} + Vec3{0, 0, 0.001f});
        const std::size_t count = stains_.size();
        spray(game, feet + flat * kLying + Vec3{0, 0.5f, 0}, {0, -1, 0}, 0, 1, 0.75f, 1.05f);
        if (stains_.size() > count || count == kMost) stains_.back().pool = true;
    }
    health_ = std::move(now);
}

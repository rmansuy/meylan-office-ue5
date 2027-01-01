#include "game/debris.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

constexpr std::size_t kMost = 700;  // the oldest ones go first
constexpr float kGravity = 9.8f;
constexpr float kBounce = 0.35f;
constexpr float kStops = 0.5f;      // metres per second: too slow to bounce again
constexpr float kEnd = 0.25f;       // part of the life spent disappearing
constexpr float kEjected = 0.42f;   // of the reload of the shotgun: the pump is pulled
constexpr float kTracerSpeed = 90.0f;  // slower than a real one, to be seen
constexpr float kTracerLength = 0.7f;
constexpr float kBarrel = 0.6f;       // from the one who shoots to the end of the gun
constexpr Vec3 kBrass{0.86f, 0.62f, 0.24f};
constexpr Vec3 kRedPlastic{0.62f, 0.05f, 0.04f};
constexpr Vec3 kSmoke{0.62f, 0.62f, 0.62f};
constexpr Vec3 kFire{1.0f, 0.36f, 0.07f};
constexpr Vec3 kSoot{0.10f, 0.09f, 0.08f};
constexpr Vec3 kGlass{0.70f, 0.86f, 0.90f};

bool falls(Debris::Look look) { return look != Debris::Look::Puff && look != Debris::Look::Fire && look != Debris::Look::Tracer; }

}  // namespace

float Debris::Piece::shown() const { return std::clamp((1 - age / life) / kEnd, 0.0f, 1.0f); }

Vec3 Debris::Piece::drawn() const {
    if (look == Look::Puff || look == Look::Fire) return size * (1 + 2.5f * std::sqrt(age / life));
    if (look == Look::Tracer) return size;
    return size * shown();
}

Mat4 Debris::Piece::turned() const {
    Vec3 around = axis;
    float turn = angle;
    if ((look == Look::Spark || look == Look::Tracer || (look == Look::Drop && !still)) && dot(speed, speed) > 0) {  // long towards where it goes
        const Vec3 way = normalize(speed);
        const Vec3 side = cross({0, 1, 0}, way);
        around = dot(side, side) > 1e-6f ? normalize(side) : Vec3{1, 0, 0};
        turn = std::acos(std::clamp(way.y, -1.0f, 1.0f));
    }
    const float c = std::cos(turn), s = std::sin(turn);
    const auto column = [&](Vec3 v) { return v * c + cross(around, v) * s + around * (dot(around, v) * (1 - c)); };
    const Vec3 x = column({1, 0, 0}), y = column({0, 1, 0}), z = column({0, 0, 1});
    return {{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, place.x, place.y, place.z, 1}};
}

void Debris::follow(const Game& game, float dt) {
    if (game.elapsed() < elapsed_) {  // a new game
        pieces_.clear();
        shots_ = 0;
    }
    elapsed_ = game.elapsed();
    move(dt);

    const Arsenal& arsenal = game.arsenal();
    if (game.shots() > shots_ && arsenal.spec().reach == 0) {
        const Camera eyes = game.camera();
        const Vec3 end = eyes.position + eyes.forward() * 0.95f + eyes.right() * 0.10f - eyes.up() * 0.10f;
        if (arsenal.kind() == WeaponKind::Shotgun)
            for (int i = 0; i < 3; ++i) smoke(end, eyes.forward() * dice_.between(0.3f, 1.2f) + Vec3{0, 0.2f, 0}, kSmoke, 0.06f, 0.7f);
        else {
            eject(game, Look::Case);
            if (game.shots() % 5 == 0) smoke(end, eyes.forward() * 0.5f + Vec3{0, 0.3f, 0}, kSmoke, 0.04f, 0.6f);
        }
    }
    shots_ = game.shots();
    const float reloaded = arsenal.reloaded();
    if (arsenal.kind() == WeaponKind::Shotgun && arsenal.reloading() && reloaded_ < kEjected && reloaded >= kEjected) eject(game, Look::Shell);
    reloaded_ = arsenal.reloading() ? reloaded : 0;

    const float amount = game.hits().size() > 3 ? 0.45f : 1;
    for (const Hit& hit : game.hits()) add_hit(game, hit, amount);
    for (const Hit& hit : game.stray()) add_hit(game, hit, 0.6f);
    for (const Gunshot& shot : game.gunfire()) add_tracer(shot);
    for (const Vec3& place : game.grenades().blasts()) blow_up(game, place);
    if (pieces_.size() > kMost) pieces_.erase(pieces_.begin(), pieces_.end() - kMost);
}

void Debris::move(float dt) {
    for (Piece& piece : pieces_) {
        piece.age += dt;
        if (piece.still) continue;
        if (!falls(piece.look)) {
            if (piece.look != Look::Tracer) piece.speed = piece.speed * std::exp(-2.5f * dt);
            piece.place = piece.place + piece.speed * dt;
            continue;
        }
        piece.speed.y -= kGravity * dt;
        piece.place = piece.place + piece.speed * dt;
        piece.angle += piece.spin * dt;
        const bool round = piece.look == Look::Case || piece.look == Look::Shell;
        const float lying = piece.floor + (round ? piece.size.x : piece.size.y) / 2;
        if (piece.place.y > lying || piece.speed.y > 0) continue;
        piece.place.y = lying;
        piece.spin *= 0.6f;
        piece.speed = {piece.speed.x * 0.55f, -piece.speed.y * kBounce, piece.speed.z * 0.55f};
        if (piece.speed.y > kStops) continue;
        piece.still = true;
        // Flat on the floor: a case on its side, a piece of glass on its large face.
        const float turn = dice_.between(0, 2 * std::numbers::pi_v<float>);
        piece.axis = round ? Vec3{std::cos(turn), 0, std::sin(turn)} : Vec3{0, 1, 0};
        piece.angle = round ? std::numbers::pi_v<float> / 2 : turn;
    }
    std::erase_if(pieces_, [](const Piece& piece) { return piece.age >= piece.life; });
}

Vec3 Debris::anywhere() {
    const float up = dice_.between(-1, 1), turn = dice_.between(0, 2 * std::numbers::pi_v<float>), flat = std::sqrt(1 - up * up);
    return {flat * std::cos(turn), up, flat * std::sin(turn)};
}

Vec3 Debris::around(Vec3 way) {
    const Vec3 any = anywhere();
    return dot(any, way) < 0 ? any * -1.0f : any;
}

void Debris::add(const Game& game, Piece piece) {
    piece.axis = anywhere();
    piece.angle = dice_.between(0, 6);
    // The floor under where it goes, not only under where it starts.
    const Vec3 from = piece.place + Vec3{piece.speed.x * 0.4f, 0.01f, piece.speed.z * 0.4f};
    float down = 1000;
    for (const Box& box : game.solids())
        if (const auto distance = box.hit_by_ray(from, {0, -1, 0}); distance && *distance > 0) down = std::min(down, *distance);
    piece.floor = from.y - down;
    pieces_.push_back(piece);
}

void Debris::smoke(Vec3 place, Vec3 speed, Vec3 color, float size, float life) {
    Piece puff{Look::Puff, place, speed, {0, 1, 0}};
    puff.angle = dice_.between(0, 6);
    puff.size = Vec3{1, 1, 1} * (size * dice_.between(0.8f, 1.3f));
    puff.color = color;
    puff.life = life * dice_.between(0.8f, 1.2f);
    pieces_.push_back(puff);
}

void Debris::add_hit(const Game& game, const Hit& hit, float amount) {
    if (hit.kind == HitKind::Glass) return break_pane(game, hit);
    if (hit.kind == HitKind::Hacker) return bleed(game, hit, amount);
    const auto times = [&](int count) { return std::max(1, static_cast<int>(std::lround(static_cast<float>(count) * amount))); };
    const Vec3 start = hit.place + hit.out * 0.02f;
    if (hit.kind == HitKind::Metal) {
        // Sparks go on past the metal, as the bullet does.
        const Vec3 bounced = hit.direction - hit.out * (2 * dot(hit.direction, hit.out));
        for (int i = times(12); i > 0; --i) {
            Piece piece{Look::Spark, start, {}, {}};
            piece.speed = (around(hit.out) + bounced * 0.8f) * dice_.between(1.5f, 5);
            piece.spin = dice_.between(-9, 9);
            piece.size = {0.006f, dice_.between(0.03f, 0.09f), 0.006f};
            piece.color = {1, dice_.between(0.45f, 0.75f), 0.22f};
            piece.life = dice_.between(0.15f, 0.5f);
            add(game, piece);
        }
        smoke(start, hit.out * 0.4f, kSmoke, 0.05f, 0.4f);
        return;
    }
    const bool wood = hit.kind == HitKind::Wood, earth = hit.kind == HitKind::Earth;
    const Vec3 color = earth ? Vec3{0.20f, 0.14f, 0.08f} : hit.color;
    for (int i = times(9); i > 0; --i) {
        Piece piece{Look::Chip, start, around(hit.out) * dice_.between(0.6f, 2.8f), {}};
        piece.spin = dice_.between(-20, 20);
        const float side = dice_.between(0.005f, 0.020f);
        piece.size = wood ? Vec3{side * 0.5f, side * 0.5f, side * 3.5f} : Vec3{side, side * 0.7f, side * 1.3f};
        piece.color = color * dice_.between(0.7f, 1.0f);
        piece.life = dice_.between(1.5f, 4);
        add(game, piece);
    }
    for (int i = times(earth ? 3 : 2); i > 0; --i) smoke(start, hit.out * dice_.between(0.4f, 1.3f) + anywhere() * 0.2f, color * 0.6f + kSmoke * 0.4f, wood ? 0.06f : 0.10f, 0.9f);
}

// Drops on both sides of the wound, more behind; pieces of flesh with the last blow.
void Debris::bleed(const Game& game, const Hit& hit, float amount) {
    const auto times = [&](int count) { return std::max(1, static_cast<int>(std::lround(static_cast<float>(count) * amount))); };
    const auto drop = [&](Vec3 from, Vec3 speed) {
        Piece piece{Look::Drop, from, speed, {}};
        const float side = dice_.between(0.006f, 0.017f);
        piece.size = {side, side * dice_.between(1.2f, 3.5f), side};
        piece.color = hit.color * dice_.between(0.6f, 1.1f);
        piece.life = dice_.between(1.0f, 3.0f);
        add(game, piece);
    };
    for (int i = times(24); i > 0; --i) {
        const bool behind = i % 3 > 0;
        drop(hit.place + hit.direction * (behind ? 0.3f : 0), around(behind ? hit.direction : hit.out) * dice_.between(0.6f, 3.4f) + Vec3{0, dice_.between(0, 1.6f), 0});
    }
    for (int i = times(3); i > 0; --i) smoke(hit.place, hit.direction * dice_.between(0.3f, 1.6f) + anywhere() * 0.4f, hit.color, 0.09f, 0.5f);

    for (const Hacker& hacker : game.mission()->hackers()) {
        if (hacker.alive() || hacker.hurt < 1) continue;
        const Vec3 aside = hacker.body.feet() - hit.place;
        if (std::hypot(aside.x, aside.z) > 1) continue;  // another one, killed by the same grenade
        const Vec3 neck = hacker.body.feet() + Vec3{0, 1.5f * hacker.spec().size, 0};
        for (int i = times(hacker.headless ? 34 : 14); i > 0; --i) {
            Piece piece{Look::Flesh, hacker.headless ? neck : hit.place, {}, {}};
            piece.speed = anywhere() * dice_.between(0.5f, 3.0f) + hit.direction * dice_.between(0, 2) + Vec3{0, hacker.headless ? 2.0f : 0.8f, 0};
            piece.spin = dice_.between(-14, 14);
            const float side = dice_.between(0.012f, hacker.headless ? 0.055f : 0.035f);
            piece.size = {side, side * dice_.between(0.4f, 0.9f), side * dice_.between(0.8f, 1.8f)};
            piece.color = i % 6 == 0 ? Vec3{0.55f, 0.42f, 0.33f} : hit.color * dice_.between(0.5f, 1.3f);  // some of them are bone
            piece.life = dice_.between(9, 18);
            add(game, piece);
        }
        if (hacker.headless)
            for (int i = times(60); i > 0; --i) drop(neck, anywhere() * dice_.between(0.1f, 1.1f) + Vec3{0, dice_.between(1.0f, 4.5f), 0});
        break;
    }
}

// A ball of fire, then black smoke that stays; pieces that burn all around.
void Debris::blow_up(const Game& game, Vec3 place) {
    const Vec3 from = place + Vec3{0, 0.2f, 0};
    for (int i = 0; i < 26; ++i) {
        const Vec3 way = around({0, 1, 0});
        smoke(from + way * 0.3f, way * dice_.between(1.0f, 7), kFire * dice_.between(0.5f, 1.5f), 0.65f, 0.5f);
        pieces_.back().look = Look::Fire;
    }
    for (int i = 0; i < 34; ++i) {
        const Vec3 way = around({0, 1, 0});
        smoke(from + way * 0.4f, way * dice_.between(0.8f, 5) + Vec3{0, 1, 0}, kSoot * dice_.between(0.4f, 1.3f), 0.95f, 3.5f);
    }
    for (int i = 0; i < 70; ++i) {
        Piece piece{i % 2 ? Look::Spark : Look::Chip, from, around({0, 1, 0}) * dice_.between(3, 13), {}};
        piece.spin = dice_.between(-20, 20);
        const float side = dice_.between(0.008f, 0.035f);
        piece.size = i % 2 ? Vec3{0.010f, dice_.between(0.05f, 0.16f), 0.010f} : Vec3{side, side * 0.6f, side * 1.4f};
        piece.color = i % 2 ? Vec3{1, dice_.between(0.35f, 0.7f), 0.15f} : kSoot * dice_.between(0.8f, 2);
        piece.life = i % 2 ? dice_.between(0.3f, 1.0f) : dice_.between(2, 6);
        add(game, piece);
    }
}

void Debris::break_pane(const Game& game, const Hit& hit) {
    const Vec3 size = hit.pane->max - hit.pane->min;
    const float area = size.y * std::max(size.x, size.z);
    const int count = std::clamp(static_cast<int>(area * 45), 20, 110);
    for (int i = 0; i < count; ++i) {
        Piece piece{Look::Shard, {}, {}, {}};
        for (int axis = 0; axis < 3; ++axis) piece.place[axis] = hit.pane->min[axis] + size[axis] * dice_.between(0, 1);
        // Faster near the bullet.
        const Vec3 away = piece.place - hit.place;
        const float push = 1 / (0.5f + dot(away, away));
        piece.speed = hit.direction * (push * dice_.between(-0.7f, 1.6f)) + anywhere() * dice_.between(0.1f, 0.7f);
        piece.spin = dice_.between(-7, 7);
        piece.size = {dice_.between(0.03f, 0.16f), 0.006f, dice_.between(0.03f, 0.11f)};
        piece.color = kGlass;
        piece.life = dice_.between(4, 9);
        add(game, piece);
    }
}

void Debris::add_tracer(const Gunshot& shot) {
    const Vec3 way = shot.to - shot.from;
    const float far = std::sqrt(dot(way, way)) - kTracerLength - kBarrel;
    if (far <= 0) return;
    Piece piece{Look::Tracer, shot.from + shot.direction * (kBarrel + kTracerLength / 2), shot.direction * kTracerSpeed, {0, 1, 0}};
    piece.size = {0.012f, kTracerLength, 0.012f};
    piece.color = {1, 0.62f, 0.22f};
    piece.life = far / kTracerSpeed;
    pieces_.push_back(piece);
}

void Debris::eject(const Game& game, Look look) {
    const Camera eyes = game.camera();
    const bool shell = look == Look::Shell, large = game.arsenal().kind() == WeaponKind::MachineGun;
    const Vec3 right = eyes.right(), up = eyes.up();
    Piece piece{look, eyes.position + eyes.forward() * 0.45f + right * (large ? 0.24f : 0.17f) - up * (large ? 0.22f : 0.13f), {}, {}};
    piece.speed = right * dice_.between(1.1f, 1.9f) + up * dice_.between(1.0f, 1.8f) + eyes.forward() * dice_.between(-0.3f, 0.3f);
    piece.spin = dice_.between(10, 25);
    piece.size = shell ? Vec3{0.020f, 0.062f, 0.020f} : large ? Vec3{0.013f, 0.048f, 0.013f} : Vec3{0.010f, 0.022f, 0.010f};
    piece.color = shell ? kRedPlastic : kBrass;
    piece.life = 12;
    add(game, piece);
}

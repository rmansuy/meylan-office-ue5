#pragma once

#include <vector>

#include "core/mat4.h"
#include "core/vec3.h"
#include "game/dice.h"
#include "game/game.h"
#include "game/hit.h"

// All that flies when somebody shoots: sparks, dust, pieces of glass, empty cases. Only to be seen:
// it follows the game, and changes nothing in it.
class Debris {
public:
    // Tracer: a bullet of a hacker, that the player sees coming.
    // Plank: a large piece of furniture, that stays for a while.
    // Drop: of blood, out of the hackers. Case: of a bullet. Shell: of the shotgun.
    enum class Look { Chip, Plank, Spark, Drop, Flesh, Shard, Case, Shell, Puff, Fire, Tracer, Count };

    struct Piece {
        Look look;
        Vec3 place, speed;
        Vec3 axis;  // it turns around it
        float angle = 0, spin = 0;
        Vec3 size = {}, color = {};
        float life = 1;  // seconds
        float age = 0;
        float floor = -1000;
        bool still = false;

        float shown() const;   // 1, then down to 0 at the end of its life
        Vec3 drawn() const;    // its size now
        Mat4 turned() const;   // its place and the way it is turned
    };

    void follow(const Game& game, float dt);  // after each Game::update
    const std::vector<Piece>& pieces() const { return pieces_; }

private:
    void move(float dt);
    void add_hit(const Game& game, const Hit& hit, float amount);
    void bleed(const Game& game, const Hit& hit, float amount);
    void blow_up(const Game& game, Vec3 place);
    void break_pane(const Game& game, const Hit& hit);
    void break_fragile(const Game& game, const Wreckage::Break& one);
    void bring_down_ceiling(const Game& game, Vec3 place);
    void add_tracer(const Gunshot& shot);
    void eject(const Game& game, Look look);
    void smoke(Vec3 place, Vec3 speed, Vec3 color, float size, float life);
    void add(const Game& game, Piece piece);  // that falls
    void add(Piece piece, float floor);
    static float floor_under(const Game& game, Vec3 place);
    Vec3 around(Vec3 way);  // a direction less than a quarter turn from it
    Vec3 anywhere();

    std::vector<Piece> pieces_;
    Dice dice_;
    int shots_ = 0;
    float elapsed_ = 0;
    float reloaded_ = 1;
};

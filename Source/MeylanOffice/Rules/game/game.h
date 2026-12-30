#pragma once

// The rules of the game: moving, colliding, shooting, winning. No window, no OpenGL.

#include <optional>
#include <vector>

#include "core/camera.h"
#include "core/vec3.h"
#include "game/arrival.h"
#include "game/level.h"
#include "game/mission.h"
#include "game/weapon_motion.h"

// What the player asks for during one frame.
struct Controls {
    float strafe = 0;   // -1 left, +1 right
    float advance = 0;  // -1 backward, +1 forward
    float turn = 0;     // radians to the right
    float look_up = 0;  // radians upwards
    bool jump = false;
    bool run = false;
    bool shoot = false;
    bool restart = false;
};

// If the level has Lolo, the game is the mission; otherwise, it is to hit all the targets.
class Game {
public:
    // seed: of the mission. Another one gives another story.
    explicit Game(Level level, std::uint32_t seed = 1);

    void update(const Controls& controls, float dt);

    Camera camera() const;
    const Level& level() const { return level_; }
    const std::vector<Vec3>& impacts() const { return impacts_; }
    Vec3 feet() const { return feet_; }
    bool on_ground() const { return on_ground_; }
    float recoil() const { return recoil_; }  // 1 just after a shot, then down to 0
    int shots() const { return shots_; }
    const WeaponMotion& weapon() const { return weapon_; }
    int targets_total() const { return targets_total_; }
    int targets_hit() const { return targets_total_ - static_cast<int>(level_.targets.size()); }
    const Arrival& arrival() const { return arrival_; }
    const Mission* mission() const { return mission_ ? &*mission_ : nullptr; }
    bool won() const;
    bool lost() const;
    float elapsed() const { return elapsed_; }  // stops at the end of the game

private:
    void restart();
    void fly(Vec3 steering, bool faster, float dt);
    void stay_around();  // neither in the truck nor away from the map
    void move(int axis, float distance);
    bool is_free(Vec3 feet) const;  // whether the player can stand there
    bool climb(const Box& box);     // steps onto the box if it is low enough
    void shoot();

    Level start_;  // as in the map, to play again
    Level level_;  // now: without the targets already hit
    std::vector<Box> solids_;
    std::optional<Box> around_;  // the player stays in it; none: anywhere
    Arrival arrival_;
    std::optional<Mission> mission_;
    std::vector<Vec3> impacts_;
    Vec3 feet_;
    float yaw_ = 0;
    float pitch_ = 0;
    float fall_speed_ = 0;  // vertical speed, positive upwards
    float recoil_ = 0;
    int shots_ = 0;
    WeaponMotion weapon_;
    float climbing_ = 0;  // height just climbed that the eyes have not caught up with yet
    float elapsed_ = 0;
    int targets_total_ = 0;
    bool on_ground_ = false;
};

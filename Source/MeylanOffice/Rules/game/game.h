#pragma once

// The rules of the game: moving, colliding, shooting, winning. No window, no Unreal.

#include <optional>
#include <vector>

#include "core/camera.h"
#include "core/vec3.h"
#include "game/arrival.h"
#include "game/arsenal.h"
#include "game/dice.h"
#include "game/difficulty.h"
#include "game/flood.h"
#include "game/grenades.h"
#include "game/gunshot.h"
#include "game/health.h"
#include "game/hit.h"
#include "game/level.h"
#include "game/mission.h"
#include "game/pickups.h"
#include "game/ride.h"
#include "game/weapon_motion.h"
#include "game/wreckage.h"

// What the player asks for during one frame.
struct Controls {
    float strafe = 0;   // -1 left, +1 right
    float advance = 0;  // -1 backward, +1 forward
    float turn = 0;     // radians to the right
    float look_up = 0;  // radians upwards
    bool jump = false;
    bool run = false;
    bool shoot = false;
    bool reload = false;
    bool grenade = false;  // throws one
    std::optional<WeaponKind> take;
    int next_weapon = 0;  // +1 or -1: the one after, or before
    bool restart = false;
};

// If the level has Lolo, the game is the mission; otherwise, the player only walks around.
class Game {
public:
    // seed: of the mission. Another one gives another story.
    explicit Game(Level level, std::uint32_t seed = 1);

    void update(const Controls& controls, float dt);
    void set_difficulty(Difficulty difficulty);  // at any time; stays when the game starts again

    Camera camera() const;
    const Level& level() const { return level_; }
    const Flood& flood() const { return flood_; }  // of the toilets
    const std::vector<Hit>& impacts() const { return impacts_; }  // that leave a mark, the last ones
    const std::vector<Hit>& hits() const { return hits_; }        // of the shot of this frame, if there is one
    const std::vector<Gunshot>& gunfire() const { return gunfire_; }  // of the hackers, during this frame
    const std::vector<Hit>& stray() const { return stray_; }      // where it hits something else than the player
    const Health& health() const { return health_; }
    const std::vector<Box>& broken() const { return broken_; }    // the windows, since the beginning
    const Wreckage& wreckage() const { return wreckage_; }        // the furniture, the lamps...
    const std::vector<Box>& solids() const { return solids_; }    // without all this
    Vec3 feet() const { return feet_; }
    bool on_ground() const { return on_ground_; }
    const Grenades& grenades() const { return grenades_; }
    const Arsenal& arsenal() const { return arsenal_; }
    const Pickups& pickups() const { return pickups_; }
    std::optional<std::size_t> pickup_in_sight() const;  // the closest one, to tell what it is
    bool just_found_axe() const { return news_ > 0; }  // for a few seconds
    int shots() const { return shots_; }  // and blows of the axe
    const WeaponMotion& weapon() const { return weapon_; }
    const Arrival& arrival() const { return arrival_; }
    const Mission* mission() const { return mission_ ? &*mission_ : nullptr; }
    bool won() const;
    const Ride& ride() const { return ride_; }  // once the game is won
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
    void shoot(Vec3 from, Vec3 direction, const Damage& damage);
    void strike();  // with the axe
    void look_for_axe();
    void look_for_pickups(float dt);
    bool use(PickupKind kind);  // false when the player does not need it
    bool sees(Vec3 place) const;  // no wall before it
    void be_shot(Gunshot& shot);
    void update_grenades(bool toss, Vec3 carried, float dt);
    void blow_up(Vec3 place);
    void break_around(Vec3 place);
    void clear_away();  // what has just been broken is no longer solid
    bool open_between(Vec3 from, Vec3 to) const;  // no wall, no truck

    // What stops a bullet: the truck, or a block of solids_.
    struct Wall {
        float distance;
        std::size_t what;
        bool truck;
    };
    std::optional<Wall> wall_ahead(Vec3 from, Vec3 direction) const;
    bool strike(const Wall& wall, Vec3 from, Vec3 direction, int damage, std::vector<Hit>& hits);  // true: it was a window, the bullet goes on

    Level level_;
    Flood flood_;
    std::vector<Box> solids_;
    std::vector<Box> broken_;
    Wreckage wreckage_;
    std::optional<Box> around_;  // the player stays in it; none: anywhere
    Arrival arrival_;
    std::optional<Mission> mission_;
    std::vector<Hit> impacts_, hits_, stray_;
    std::vector<Gunshot> gunfire_;
    Health health_;
    Ride ride_;
    Difficulty difficulty_ = Difficulty::Normal;
    float fallen_ = 0;  // 0 standing, 1 on the floor
    Vec3 feet_;
    float yaw_ = 0;
    float pitch_ = 0;
    float fall_speed_ = 0;  // vertical speed, positive upwards
    Arsenal arsenal_;
    Grenades grenades_;
    Pickups pickups_;
    float shaken_ = 0;  // the eyes, by a grenade: 1, then down to 0
    Dice dice_;  // where the pellets go
    int shots_ = 0;
    float news_ = 0;  // seconds to say that the axe is found
    WeaponMotion weapon_;
    float climbing_ = 0;  // height just climbed that the eyes have not caught up with yet
    float elapsed_ = 0;
    bool on_ground_ = false;
};

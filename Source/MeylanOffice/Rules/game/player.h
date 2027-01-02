#pragma once

#include <optional>
#include <vector>

#include "core/camera.h"
#include "core/vec3.h"
#include "game/arrival.h"
#include "game/arsenal.h"
#include "game/box.h"
#include "game/controls.h"
#include "game/grenades.h"
#include "game/health.h"
#include "game/truck.h"
#include "game/weapon_motion.h"

class Archive;

// Somebody who plays: where they are, how they move and collide, their health and what they carry.
// What they do to the others and to the building is in Game.
class Player {
public:
    static constexpr float kEyes = 1.65f;  // metres, standing

    // What is around, and stops them.
    struct Room {
        const std::vector<Box>& solids;
        const Truck* truck;                // none: nullptr
        const std::optional<Box>& around;  // they stay in it; none: anywhere
    };

    // drop: how high they jump from the helicopter; 0: they are already on the ground.
    Player(Vec3 start, float yaw, float drop);

    // What is left of what they ask for: once they are down, only their eyes move.
    Controls able(const Controls& asked, float dt);
    void update(const Controls& controls, const Room& room, float elapsed, float dt);
    void recover(float dt);     // from a blast
    void shake(float amount);   // the eyes, by a grenade: up to 1
    void find_axe();
    void start_with_pistol();  // and nothing else
    void rise(Vec3 feet, float health);  // after a fall
    void hold(Vec3 feet);      // somebody carries them: they only look around, until they rise or are let go
    void let_go() { held_ = false; }
    void wait_aloft(Vec3 feet, float yaw);  // in a helicopter, far above: they look around, nobody sees them
    bool aloft() const { return aloft_; }   // until they are replaced
    bool held() const { return held_; }

    Camera camera() const;
    Vec3 feet() const { return feet_; }
    Vec3 speed() const { return speed_; }  // during the last frame
    Box body() const;                      // what a bullet meets
    bool on_ground() const { return on_ground_; }
    bool down() const { return gone_ || aloft_ || health_.down(); }
    bool gone() const { return gone_; }  // they have left the game; another one may take their number
    void leave() { gone_ = true; }
    const Arrival& arrival() const { return arrival_; }
    const WeaponMotion& weapon() const { return weapon_; }
    bool just_found_axe() const { return news_ > 0; }  // for a few seconds
    int shots() const { return shots_; }  // and blows of the axe
    void count_shot() { ++shots_; }

    Health& health() { return health_; }
    const Health& health() const { return health_; }
    Arsenal& arsenal() { return arsenal_; }
    const Arsenal& arsenal() const { return arsenal_; }
    Grenades& grenades() { return grenades_; }
    const Grenades& grenades() const { return grenades_; }

    static bool fits(Vec3 feet, const std::vector<Box>& solids);  // whether a player can stand there

    void sync(Archive& data);  // to copy it on another computer
    void put(Vec3 feet, float yaw);  // another one than the player of this computer, between two packets
    float yaw() const { return yaw_; }

private:
    void fly(Vec3 steering, bool faster, const Room& room, float dt);
    void stay_around(const Room& room);  // neither in the truck nor away from the map
    void move(int axis, float distance, const Room& room);
    bool climb(const Box& box, const Room& room);  // steps onto the box if it is low enough

    Arrival arrival_;
    Health health_;
    Arsenal arsenal_;
    Grenades grenades_;
    WeaponMotion weapon_;
    Vec3 feet_, speed_;
    float yaw_ = 0;
    float pitch_ = 0;
    float fall_speed_ = 0;  // vertical speed, positive upwards
    float fallen_ = 0;      // 0 standing, 1 on the floor
    float shaken_ = 0;      // the eyes, by a grenade: 1, then down to 0
    float news_ = 0;        // seconds to say that the axe is found
    float climbing_ = 0;    // height just climbed that the eyes have not caught up with yet
    float elapsed_ = 0;     // of the game
    int shots_ = 0;
    bool on_ground_ = false;
    bool gone_ = false;
    bool held_ = false;
    bool aloft_ = false;
};

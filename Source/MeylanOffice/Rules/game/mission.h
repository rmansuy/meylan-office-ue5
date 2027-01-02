#pragma once

#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "game/damage.h"
#include "game/dice.h"
#include "game/difficulty.h"
#include "game/glide.h"
#include "game/gunshot.h"
#include "game/hacker.h"
#include "game/level.h"
#include "game/lolo.h"
#include "game/nav_grid.h"
#include "game/route.h"
#include "game/truck.h"

class Archive;

// The story: hackers come in waves to kidnap Lolo, the head of IT, one truck for each wave. They
// look for Lolo, who hides, flees and punches. The one who holds Lolo long enough carries them to
// the truck. Shooting the kidnapper enough sets Lolo free. The later the wave, the more kinds of
// hackers in it: the last one ends with their boss. Some have a gun, and shoot at the player.
class Mission {
public:
    enum class State { Playing, Won, Lost };
    enum class Kind { Waves, Hunt };  // Hunt: a player is Lolo, and the hackers never stop coming

    // The level must have Lolo and a truck_path. Another seed gives another story.
    explicit Mission(const Level& level, std::uint32_t seed = 1, Kind kind = Kind::Waves);

    void restart();  // for another story
    void set_difficulty(Difficulty difficulty) { difficulty_ = difficulty; }  // for the hackers to come, and how all of them aim
    // The players, always in the same order: between the feet; none for one that nobody can shoot at.
    using Players = std::vector<std::optional<Vec3>>;
    void update(float dt, const Players& players = {});

    // In a hunt, before each update(): what the player who is Lolo does, and how many hackers there must be.
    struct Played {
        Vec3 feet;
        float yaw = 0;
        bool down = false;
        bool taken = false;  // by another player
    };
    void follow(const Played& lolo, int hackers);
    void report();                  // somebody sees Lolo, and tells the hackers
    void release_lolo();            // by the one who carries them, if it is one of these hackers
    void take_away();               // Lolo is in the truck, brought by another player
    Vec3 standing_room(Vec3 near) const;  // where somebody can stand

    // A shot, stopped by a wall at max_distance. Returns the distance to the hacker it hits, if any.
    // player: the number of the one who shoots.
    std::optional<float> shoot(Vec3 origin, Vec3 direction, float max_distance, const Damage& damage, int player = 0);

    // The hacker with this number, by something else than a bullet.
    void hurt(int number, int damage, bool headless, int player = 0);

    void hear_shot(Vec3 from, int player = 0);  // the ones close enough come and see

    const std::vector<Gunshot>& gunshots() const { return gunshots_; }  // of the hackers, since the last update

    State state() const { return state_; }
    const std::vector<Hacker>& hackers() const { return hackers_; }
    const Lolo& lolo() const { return lolo_; }
    const Truck& truck() const { return truck_; }
    const Hacker* kidnapper() const;  // null if Lolo is free
    const Hacker* boss() const;  // null when they are not there, or down
    bool seen() const { return known_ > 0; }       // the hackers know where Lolo is
    bool attacked() const { return attacked_; }    // somebody holds Lolo, who struggles
    int wave() const { return wave_; }  // from 1; 0 before the first one
    static int waves();
    int hackers_left() const;  // in this wave, the ones to come included

    // To copy it on another computer, and to show it there between two packets.
    void sync(Archive& data);
    void fade(float dt);        // what has just been hit
    void glide(float part);     // see Glide
    void show(const std::vector<Gunshot>& gunshots, bool punched);

private:
    void send_hackers(float dt);
    void fill_team(float dt);  // in a hunt
    Hacker& send(HackerKind kind, bool armed);
    bool can_be_held() const { return kind_ == Kind::Waves || (played_.down && !played_.taken); }  // Lolo
    void look_for_lolo(float dt);
    bool sees_lolo(const Hacker& hacker) const;
    bool sees(const Hacker& hacker, Vec3 place, float far) const;
    bool aim_at(Vec3 player, Hacker& hacker, float dt);  // false: they have better to do
    static void let_go(Hacker& hacker);  // of Lolo
    void wound(Hacker& hacker, int damage, bool headless, int player);
    std::optional<Vec3> player(int number) const;  // none: not there, or nobody can shoot at them
    std::optional<Vec3> opponent(const Hacker& hacker) const { return player(hacker.against); }
    void choose_opponent(Hacker& hacker, float dt);
    void pull_trigger(Hacker& hacker);
    void notice_player(Vec3 place);
    void take_cover(Hacker& hacker);
    bool use_cover(Vec3 player, Hacker& hacker, float dt);  // false: they do something else
    bool hunt(Hacker& hacker, float dt);
    void look_around(Hacker& hacker, float seconds);
    void guard(Hacker& hacker, const Hacker& kidnapper, float dt);  // the one who carries Lolo
    void move_hacker(Hacker& hacker, float dt);
    void search(Hacker& hacker, float dt);
    void look_into(Hacker& hacker, std::size_t spot);
    const Place& spot(std::size_t number) const;  // the desk, the hiding places, then the corners
    std::size_t spots() const { return ground_->places.size() + ground_->corners.size(); }
    void close_in(Hacker& hacker);

    // What does not change from one game to the next, shared by the copies.
    struct Ground {
        std::vector<Box> walls;  // what cannot be seen through
        NavGrid grid;
        int home;
        float home_yaw;
        std::vector<Place> places;   // the desk first, then the hiding places
        std::vector<Place> corners;  // all over the building: to go by
        Place truck;                 // behind its doors
        Truck away;
        std::optional<Place> axe;    // of Lolo
        std::optional<Place> back_door;
    };
    std::shared_ptr<const Ground> ground_;
    Dice dice_;
    Difficulty difficulty_ = Difficulty::Normal;

    Kind kind_;
    Played played_;
    int team_ = 0;
    State state_ = State::Playing;
    Lolo lolo_;
    Truck truck_;
    std::vector<Hacker> hackers_;
    std::vector<Gunshot> gunshots_;
    NavGrid::Field to_lolo_;
    int to_lolo_point_ = -1;  // where Lolo was when to_lolo_ was computed
    float to_lolo_age_ = 0;
    Players players_;  // now
    std::map<int, Glide> glides_;  // on a copy: of the hackers, by their number, and of Lolo, the number -1
    float truck_from_ = 0, truck_to_ = 0;
    std::optional<Vec3> player_seen_;  // the last one that a hacker saw or heard
    NavGrid::Field to_player_;
    int to_player_point_ = -1;
    float to_player_age_ = 0;
    float known_ = 0;         // seconds before the hackers lose Lolo's track
    float look_ = 0;          // seconds before they look around again
    bool attacked_ = false;
    int wave_ = 0;
    int to_send_ = 0;
    int sent_ = 0;    // since the beginning
    float wait_ = 0;  // before the next hacker or the next wave
};

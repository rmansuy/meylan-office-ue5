#pragma once

// The rules of the game: what the players do to the building and to the hackers, winning. No window, no Unreal.

#include <cstdint>
#include <optional>
#include <vector>

#include "core/vec3.h"
#include "game/command.h"
#include "game/controls.h"
#include "game/deathmatch.h"
#include "game/dice.h"
#include "game/difficulty.h"
#include "game/events.h"
#include "game/flood.h"
#include "game/glide.h"
#include "game/gunshot.h"
#include "game/hit.h"
#include "game/hunt.h"
#include "game/level.h"
#include "game/mission.h"
#include "game/mode.h"
#include "game/pickups.h"
#include "game/player.h"
#include "game/ride.h"
#include "game/trail.h"
#include "game/wreckage.h"

class Archive;

// If the level has Lolo, the game is the mission, a hunt, or a deathmatch; otherwise, the players only walk around.
// What it tells about "the player" (feet, health, arsenal...) is about the one who plays on this computer.
class Game {
public:
    // seed: of the mission. Another one gives another story.
    explicit Game(Level level, std::uint32_t seed = 1, Mode mode = Mode::Mission);

    static constexpr std::size_t kMostPlayers = 8;

    void update(const Controls& controls, float dt);  // of the player of this computer; the others do nothing
    void play(const std::vector<Controls>& controls, float dt);  // one for each player; a missing one does nothing
    // The same for players whose frames do not last the same time. One without a command waits.
    void play(const std::vector<std::vector<Command>>& commands, float dt);
    std::size_t join();             // one more player, who starts next to the others: their number
    void leave(std::size_t player);  // the others keep their numbers
    void watch(std::size_t player);  // the one who plays on this computer: the first one, unless told
    void only_watch();              // the player of this computer leaves; the game waits for the others
    void set_mode(Mode mode);        // starts another game
    void set_difficulty(Difficulty difficulty);  // at any time; stays when the game starts again

    const std::vector<Player>& players() const { return players_; }  // at least one
    const Player& me() const { return players_[me_]; }
    bool axe_taken() const;  // by any of them
    bool empty() const;      // they have all left, or are still to come: nothing happens
    // Only on the computer that decides. Of a deathmatch: see Deathmatch.
    struct Tally {
        int kills = 0;  // hackers, or players
        int falls = 0;
    };
    Tally tally(std::size_t player) const;  // since the game started
    const std::vector<Vec3>& blasts() const { return blasts_; }  // of the grenades of all the players, during this frame

    Camera camera() const { return me().camera(); }
    const Level& level() const { return level_; }
    const Flood& flood() const { return flood_; }  // of the toilets
    const std::vector<Hit>& impacts() const { return impacts_; }  // that leave a mark, the last ones
    const std::vector<Hit>& hits() const { return hits_; }        // of the shot of this frame, if there is one
    const std::vector<Gunshot>& gunfire() const { return gunfire_; }  // of the hackers, during this frame
    const std::vector<Hit>& stray() const { return stray_; }      // where it hits something else than the player
    const Health& health() const { return me().health(); }
    const std::vector<Box>& broken() const { return broken_; }    // the windows, since the beginning
    const Wreckage& wreckage() const { return wreckage_; }        // the furniture, the lamps...
    const std::vector<Box>& solids() const { return solids_; }    // without all this
    Vec3 feet() const { return me().feet(); }
    bool on_ground() const { return me().on_ground(); }
    const Grenades& grenades() const { return me().grenades(); }
    const Arsenal& arsenal() const { return me().arsenal(); }
    const Pickups& pickups() const { return pickups_; }
    std::optional<PickupKind> just_taken() const;  // by the player of this computer
    std::optional<std::size_t> pickup_in_sight() const;  // the closest one, to tell what it is
    bool just_found_axe() const { return me().just_found_axe(); }  // for a few seconds
    int shots() const { return me().shots(); }  // and blows of the axe
    const WeaponMotion& weapon() const { return me().weapon(); }
    const Arrival& arrival() const { return me().arrival(); }
    // In a hunt too: with Lolo, the truck, and the hackers that nobody plays.
    const Mission* mission() const { return mission_ ? &*mission_ : nullptr; }
    Mode mode() const { return mode_; }
    const Deathmatch* match() const { return match_ ? &*match_ : nullptr; }
    const Hunt* hunt() const { return hunt_ ? &*hunt_ : nullptr; }
    bool hands_full() const { return hunt_ && hunt_->carrier() == static_cast<int>(me_); }  // the player of this computer carries Lolo
    bool lolo_carried() const { return mission_ && (mission_->kidnapper() || (hunt_ && hunt_->carrier() != Hunt::kNobody)); }
    std::optional<std::size_t> rival_in_sight() const;  // in a deathmatch: the player whom this one aims at
    bool axe_waits() const;  // in its place, for the one who finds it
    bool over() const { return won() || lost() || (match_ && match_->over()) || (hunt_ && hunt_->over()); }
    bool may_start_again() const { return match_ ? match_->may_start_again() : hunt_ ? hunt_->may_start_again() : over(); }
    bool won() const;  // neither in a deathmatch nor in a hunt
    const Ride& ride() const { return ride_; }  // once the game is won
    bool lost() const;
    float elapsed() const { return elapsed_; }  // stops at the end of the game

    // On the computer that decides, for the others.
    std::uint32_t story() const { return story_; }  // how many games were started
    Events events() const;      // of this frame
    void sync(Archive& data);   // everything that another computer shows

    // On the others: a copy of its game, that decides nothing.
    void begin_copy(float dt);                      // each frame, before what follows
    void copy_again(std::uint32_t story, Mode mode);  // another game starts
    void copy(Archive& data, std::size_t player);   // player: the number of the one who plays here
    void show(const Events& events);
    void predict(const Command& command);           // what the player of this computer does, without waiting
    void glide(float part);                         // the others, see Glide
    float told() const { return told_; }            // when, in the game, the last packet was true

private:
    void restart();
    int alive() const;  // hackers of the mission
    Player newcomer();  // next to the others, or far from them in a deathmatch
    Player fighter();
    Player lolo_played();
    Player hunter();  // next to the truck
    Player jumper();  // Roro, from the helicopter
    void wait_aloft(Player& roro, float dt);
    Player starter() const;  // where the level says, next to the others
    bool versus() const { return match_ || hunt_; }  // the players against each other
    bool enemies(int a, int b) const { return match_ ? a != b : hunt_ && hunt_->enemies(a, b); }
    void tell_mission();       // in a hunt: what the player who is Lolo does
    void carry_lolo(float dt);  // in a hunt: who lifts Lolo, where Lolo is then, and the truck
    void report_lolo();        // in a hunt: a player sees Lolo
    std::vector<Vec3> arena() const;  // the places where they come back
    Controls allowed(Player& player, const Command& command);
    Player::Room room() const { return {solids_, mission_ ? &mission_->truck() : nullptr, around_}; }
    void obey(Player& player, const Command& command);
    void handle_grenades(Player& player, bool toss, float dt);  // without what they do
    void shoot(Player& player);
    void shoot(const Player& player, Vec3 from, Vec3 direction, const Damage& damage);
    void strike(Player& player);  // with the axe
    // What a shot of a player meets first: another player, or a hacker of the mission. The distance, if any.
    std::optional<float> hit_somebody(const Player& player, Vec3 from, Vec3 direction, float max_distance, const Damage& damage);
    void wound(Player& victim, int damage, Vec3 from, const Player& by, WeaponKind weapon);
    void look_for_axe(Player& player);
    void look_for_pickups(Player& player);
    static bool use(Player& player, PickupKind kind);  // false when they do not need it
    bool sees(const Player& player, Vec3 place) const;  // no wall before it
    int number(const Player& player) const { return static_cast<int>(&player - players_.data()); }
    Box body_seen(std::size_t player) const;  // where the one who acts now sees them
    void be_shot(Gunshot& shot);
    void update_grenades(Player& player, bool toss, float dt);
    void blow_up(const Player& player, Vec3 place);  // player: whose grenade it was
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
    std::optional<Box> around_;  // the players stay in it; none: anywhere
    std::vector<Player> players_;
    std::size_t me_ = 0;
    bool watches_ = false;        // the first number is kept for who only watches
    std::vector<Tally> tallies_;  // by their number
    Mode mode_ = Mode::Mission;
    std::uint32_t seed_;
    std::optional<Mission> mission_;
    std::optional<Deathmatch> match_;
    std::optional<Hunt> hunt_;
    std::vector<Vec3> arena_;     // once there has been a deathmatch
    std::vector<Trail> trails_;   // of the players, when they are against each other
    float seen_ = -1;             // of the command that is obeyed, see Command
    std::vector<Hit> impacts_, hits_, stray_;
    std::vector<Gunshot> gunfire_;
    std::vector<Vec3> blasts_;
    std::vector<std::uint16_t> panes_;  // the windows of broken_, in Level::boxes
    std::vector<Glide> glides_;  // on a copy, of the players
    std::uint32_t story_ = 0;
    float told_ = 0;  // on a copy: the last time that is known of the game of the host
    Ride ride_;
    Difficulty difficulty_ = Difficulty::Normal;
    Pickups pickups_;
    Dice dice_;  // where the pellets go
    float elapsed_ = 0;
};

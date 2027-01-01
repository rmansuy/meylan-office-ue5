#pragma once

// The rules of the game: what the players do to the building and to the hackers, winning. No window, no Unreal.

#include <cstdint>
#include <optional>
#include <vector>

#include "core/vec3.h"
#include "game/command.h"
#include "game/controls.h"
#include "game/dice.h"
#include "game/difficulty.h"
#include "game/events.h"
#include "game/flood.h"
#include "game/glide.h"
#include "game/gunshot.h"
#include "game/hit.h"
#include "game/level.h"
#include "game/mission.h"
#include "game/pickups.h"
#include "game/player.h"
#include "game/ride.h"
#include "game/wreckage.h"

class Archive;

// If the level has Lolo, the game is the mission; otherwise, the players only walk around.
// What it tells about "the player" (feet, health, arsenal...) is about the one who plays on this computer.
class Game {
public:
    // seed: of the mission. Another one gives another story.
    explicit Game(Level level, std::uint32_t seed = 1);

    static constexpr std::size_t kMostPlayers = 8;

    void update(const Controls& controls, float dt);  // of the player of this computer; the others do nothing
    void play(const std::vector<Controls>& controls, float dt);  // one for each player; a missing one does nothing
    // The same for players whose frames do not last the same time. One without a command waits.
    void play(const std::vector<std::vector<Command>>& commands, float dt);
    std::size_t join();             // one more player, who starts next to the others: their number
    void leave(std::size_t player);  // the others keep their numbers
    void watch(std::size_t player);  // the one who plays on this computer: the first one, unless told
    void set_difficulty(Difficulty difficulty);  // at any time; stays when the game starts again

    const std::vector<Player>& players() const { return players_; }  // at least one
    const Player& me() const { return players_[me_]; }
    bool axe_taken() const;  // by any of them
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
    const Mission* mission() const { return mission_ ? &*mission_ : nullptr; }
    bool won() const;
    const Ride& ride() const { return ride_; }  // once the game is won
    bool lost() const;
    float elapsed() const { return elapsed_; }  // stops at the end of the game

    // On the computer that decides, for the others.
    std::uint32_t story() const { return story_; }  // how many games were started
    Events events() const;      // of this frame
    void sync(Archive& data);   // everything that another computer shows

    // On the others: a copy of its game, that decides nothing.
    void begin_copy(float dt);                      // each frame, before what follows
    void copy_again(std::uint32_t story);           // another game starts
    void copy(Archive& data, std::size_t player);   // player: the number of the one who plays here
    void show(const Events& events);
    void predict(const Command& command);           // what the player of this computer does, without waiting
    void glide(float part);                         // the others, see Glide

private:
    void restart();
    Player newcomer() const;  // next to the others
    Player::Room room() const { return {solids_, mission_ ? &mission_->truck() : nullptr, around_}; }
    void obey(Player& player, const Controls& controls, float dt);
    void handle_grenades(Player& player, bool toss, float dt);  // without what they do
    void shoot(Player& player);
    void shoot(const Player& player, Vec3 from, Vec3 direction, const Damage& damage);
    void strike(Player& player);  // with the axe
    void look_for_axe(Player& player);
    void look_for_pickups(Player& player);
    static bool use(Player& player, PickupKind kind);  // false when they do not need it
    bool sees(const Player& player, Vec3 place) const;  // no wall before it
    int number(const Player& player) const { return static_cast<int>(&player - players_.data()); }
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
    std::optional<Mission> mission_;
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

#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/vec3.h"
#include "game/game.h"

// A sound to play now: the name of a folder of data/sounds.
struct SoundCue {
    std::string name;
    std::optional<Vec3> place;  // none: in the ears of the player
    float volume = 1;
    bool lolo = false;  // said by Lolo: stops what Lolo was saying
    bool hero = false;  // said by the player
    bool boss = false;  // said by the boss of the hackers

    bool voice() const { return lolo || hero || boss; }
    bool signal() const;  // tells something to the player: it comes from nowhere in the building
};

// Decides what is heard, by comparing the game with what it was one frame before.
class SoundDirector {
public:
    // To call after each Game::update. talking: a line of Lolo or of the player
    // is not over; the noises are lower meanwhile.
    std::vector<SoundCue> listen(const Game& game, float dt, bool talking);

    static Vec3 mouth(const Mission& mission);  // where Lolo talks from
    static Vec3 mouth(const Hacker& hacker);

private:
    void remember(const Game& game);
    void hear_shot(const Game& game, std::vector<SoundCue>& cues) const;
    void hear_cases(const Game& game, float dt, std::vector<SoundCue>& cues);
    void hear_grenades(const Game& game, std::vector<SoundCue>& cues) const;
    void hear_wreckage(const Game& game, std::vector<SoundCue>& cues) const;
    void hear_weapon(const Arsenal& arsenal, std::vector<SoundCue>& cues) const;
    void hear_gunfire(const Game& game, std::vector<SoundCue>& cues) const;  // of the hackers
    void hear_pain(const Game& game, float dt, std::vector<SoundCue>& cues);  // of the hackers and of the player
    void hear_others(const Game& game, float dt, std::vector<SoundCue>& cues);  // the other players, and what their shots hit
    void hear_match(const Deathmatch& match, int me, std::vector<SoundCue>& cues) const;
    void hear_hunt(const Game& game, float dt, std::vector<SoundCue>& cues);
    void hear_steps(const Game& game, std::vector<SoundCue>& cues);
    void hear_water(const Game& game, float dt, bool talking, std::vector<SoundCue>& cues);
    void hear_vehicles(const Game& game, float dt, std::vector<SoundCue>& cues);
    void hear_mission(const Mission& mission, float dt, bool talking, std::vector<SoundCue>& cues);

    // Another player, one frame before.
    struct Other {
        int shots = 0, swings = 0, wounds = 0;
        float stride = 0;
        Vec3 feet;
        bool down = false;
    };
    std::map<std::size_t, Other> others_;

    // The game one frame before.
    bool started_ = false;
    int me_ = 0;  // the number of the player who is heard
    float elapsed_ = 0;
    int shots_ = 0;
    int clicks_ = 0;
    int reloads_ = 0;
    int thrown_ = 0, bounces_ = 0;  // grenades
    int taken_ = 0;                 // pickups
    WeaponKind weapon_ = WeaponKind::Pistol;
    float spin_ = 0;
    bool faster_ = false;  // the barrels of the machine gun, one frame before
    Vec3 feet_;
    std::vector<float> walked_;  // by each hacker
    std::map<int, int> health_;  // of each hacker, by number
    std::map<int, float> crying_;  // seconds before each of them can scream again; -1: the player
    std::set<int> aiming_;       // the numbers of the hackers who aim
    int wounds_ = 0;             // of the player
    bool down_ = false;
    float left_ = Deathmatch::kLasts;  // of a deathmatch or of a hunt
    bool over_ = false;
    int wave_ = 0;
    int hackers_left_ = 0;
    bool kidnapped_ = false;
    int punches_ = 0;
    int swings_ = 0;
    bool has_axe_ = false, lolo_has_axe_ = false;
    Truck::State truck_ = Truck::State::Away;
    Arrival::Phase phase_ = Arrival::Phase::Landed;
    Mission::State state_ = Mission::State::Playing;

    bool boss_known_ = false;       // they have said who they are
    bool boss_talks_next_ = false;  // Lolo and the boss take turns
    float stride_ = 0;   // metres walked by the player since the last step
    float silence_ = 0;  // seconds before Lolo talks again
    float case_ = 0;     // seconds before it touches the floor
    bool wet_ = false;   // the player has already walked in the water
    float rotor_ = 0, engine_ = 0, water_ = 0;  // seconds before they are heard again: short sounds, one after the other
};

#pragma once

#include <vector>

#include "game/arsenal.h"

class Archive;

// Everyone against everyone: who wins is the one who shot the most others when the time is over. It counts, and
// tells when somebody comes back; who is hit, and where they come back, is the business of Game.
class Deathmatch {
public:
    static constexpr float kLasts = 600;       // seconds
    static constexpr float kBeforeBack = 3;    // seconds on the floor
    static constexpr float kProtected = 2;     // seconds without being hurt, once back
    static constexpr float kShowsScores = 5;   // seconds at the end before another game can start
    static constexpr int kNobody = -1;

    struct Score {
        int kills = 0;
        int falls = 0;
    };
    struct Kill {
        int killer = kNobody;  // nobody: their own grenade
        int victim = 0;
        WeaponKind weapon = WeaponKind::Count;  // Count: a grenade
        float age = 0;                          // seconds
    };

    void join(int player);   // from zero
    void leave(int player);
    void update(float dt);

    void fall(int victim, int killer, WeaponKind weapon);
    void attack(int player);               // who attacks is not protected any more
    bool must_come_back(int player) const;  // now
    void come_back(int player);

    bool waiting() const;  // for a second player: the time does not go by
    bool over() const { return left_ <= 0; }
    bool may_start_again() const { return over_for_ >= kShowsScores; }
    float left() const { return left_; }              // seconds
    bool is_protected(int player) const;
    float before_back(int player) const;              // seconds; 0 for who is not on the floor
    Score score(int player) const;
    std::vector<int> ranking() const;                 // the ones who are there, the best first
    int winner() const;                               // kNobody when several are as good
    const std::vector<Kill>& news() const { return news_; }  // the last ones, for a few seconds

    static int damage(int to_a_hacker);  // what a shot does to a player: a little less, to have time to answer

    void sync(Archive& data);  // to copy it on another computer

private:
    struct Fighter {
        bool here = false;
        bool down = false;
        Score score;
        float back = 0;
        float safe = 0;
    };
    const Fighter* find(int player) const;

    std::vector<Fighter> fighters_;  // by their number
    std::vector<Kill> news_;
    float left_ = kLasts;
    float over_for_ = 0;
};

#pragma once

#include <vector>

class Archive;

// One player is Lolo, alone and hard to stop; the others are the hackers, who must carry Lolo to their truck before the
// time is over. In a rescue, one more is Roro: they jump from the helicopter after a while, and fight with Lolo.
// Each round, another one is Lolo. It counts, and tells who comes back and when Lolo breaks free; where they
// are and who is hit is the business of Game, and the hackers that nobody plays are the one of Mission.
class Hunt {
public:
    static constexpr float kLasts = 480;      // seconds
    static constexpr float kBeforeBack = 5;   // seconds on the floor, for a hacker
    static constexpr float kProtected = 2;    // seconds without being hurt: a hacker once back, Lolo once free
    static constexpr float kStunned = 2;      // seconds for the one whom Lolo leaves
    static constexpr float kGrabs = 1;        // seconds to lift Lolo
    static constexpr float kShowsEnd = 5;     // seconds before another round can start
    static constexpr float kRisesWith = 50;   // health of Lolo once free
    static constexpr float kRoroComes = 60;   // seconds after the start
    static constexpr float kRoroBack = 20;    // seconds, once down
    static constexpr int kTeam = 5;           // hackers at least: the ones that nobody plays fill it
    static constexpr int kMore = 2;           // hackers, while Roro is there
    static constexpr int kNobody = -1;
    static constexpr float kNever = -1;

    enum class End { None, Held, Taken };  // Held: Lolo has won

    explicit Hunt(bool rescue = false) : rescue_(rescue) {}

    void join(int player);   // a hacker; Lolo if they are the first one; Roro if nobody is, in a rescue
    void leave(int player);
    void next_round();       // the next player is Lolo; kNobody when there is no player
    void update(float dt);

    bool here(int player) const { return find(player) && find(player)->here; }
    int lolo() const { return lolo_; }
    bool is_lolo(int player) const { return player == lolo_; }
    bool rescue() const { return rescue_; }
    int roro() const { return roro_; }      // kNobody: none yet, or they have left
    bool is_roro(int player) const { return player == roro_ && player != kNobody; }
    bool with_lolo(int player) const { return is_lolo(player) || is_roro(player); }  // the two friends
    bool enemies(int a, int b) const { return with_lolo(a) != with_lolo(b); }
    bool roro_waits() const;                // in the helicopter: not yet on the floor after a fall
    int hackers_to_add() const;  // that nobody plays

    void fall(int player);
    bool must_come_back(int player) const;  // now: never Lolo
    void come_back(int player);
    float before_back(int player) const;    // seconds; 0 for who is not on the floor
    bool is_protected(int player) const;
    bool is_stunned(int player) const;
    void attack(int player);                // who attacks is not protected any more

    // Once Lolo is down. Each click counts, the trigger held does not. carried: by anybody, a player or not.
    void struggle(bool pulled, bool carried, float dt);
    bool lolo_down() const;
    float freed() const { return freed_; }  // from 0 to 1
    void help(float dt);                    // Roro is next to Lolo, on the floor
    void grab(int player, float dt);        // next to Lolo during this time
    int carrier() const { return carrier_; }  // a player; kNobody: none of them
    void drop();
    void rise();                            // Lolo is free

    void end(End how);
    End ending() const { return end_; }
    bool over() const { return end_ != End::None; }
    bool may_start_again() const { return over_for_ >= kShowsEnd; }
    float left() const { return left_; }    // seconds
    float held(int player) const;           // how long they held the last time they were Lolo; kNever: not yet
    std::vector<int> ranking() const;       // the ones who are there, the longest first

    static int damage_to_lolo(int to_a_player);

    void sync(Archive& data);  // to copy it on another computer

private:
    struct Member {
        bool here = false;
        bool down = false;
        bool fell = false;  // during this round
        float back = 0, safe = 0, stunned = 0;
        float held = kNever;
    };
    const Member* find(int player) const;
    Member* find(int player);
    void call_roro(int player);  // they come later

    std::vector<Member> members_;  // by their number
    int lolo_ = kNobody;
    int carrier_ = kNobody;
    int roro_ = kNobody;
    bool rescue_ = false;
    int falls_ = 0;          // of Lolo: each time, it is harder to break free
    float grabbing_ = 0;     // seconds
    float freed_ = 0;
    bool pulled_ = false;
    float clicked_ = 0;      // seconds since the last click
    float left_ = kLasts;
    float over_for_ = 0;
    End end_ = End::None;
};

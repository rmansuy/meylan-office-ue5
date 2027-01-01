#pragma once

#include <vector>

#include "core/vec3.h"
#include "game/box.h"

class Archive;

// The grenades of the player: the ones left, and the ones in the air or on the floor.
class Grenades {
public:
    static constexpr int kPerWave = 3;
    static constexpr int kInBox = 2;
    static constexpr int kMost = 6;

    struct Grenade {
        Vec3 place, speed;
        float fuse;        // seconds before it blows up
        float turned = 0;  // radians
    };

    explicit Grenades(int left = kPerWave) : left_(left) {}

    // False when there is none left, or when the last one has just been thrown.
    bool toss(Vec3 from, Vec3 ahead, Vec3 carried);  // carried: the speed of the one who throws
    void update(const std::vector<Box>& walls, float dt);
    void start_wave(int wave);  // three again, or more when some were found, if it is a new one
    void find() { left_ += kInBox; }
    bool needs_more() const { return left_ + kInBox <= kMost; }

    int left() const { return left_; }
    int thrown() const { return thrown_; }    // since the beginning
    int bounces() const { return bounces_; }  // since the beginning
    const std::vector<Grenade>& flying() const { return flying_; }
    const std::vector<Vec3>& blasts() const { return blasts_; }  // since the last update

    // How much it hurts at this distance, in metres, when nothing is between.
    static int damage(float distance);           // to a hacker
    static int damage_to_player(float distance);
    static constexpr float kReach = 7.0f;        // metres
    static constexpr float kSevers = 2.0f;       // metres: closer, nobody keeps their head
    static constexpr float kBreaks = 9.0f;       // metres: the windows
    void sync(Archive& data);  // to copy it on another computer

private:
    void move(Grenade& grenade, const std::vector<Box>& walls, float dt);

    std::vector<Grenade> flying_;
    std::vector<Vec3> blasts_;
    int left_;
    int wave_ = 1;  // the first three are for the first wave
    int thrown_ = 0;
    int bounces_ = 0;
    float ready_in_ = 0;  // seconds before the next one
};

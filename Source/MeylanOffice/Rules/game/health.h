#pragma once

#include "core/vec3.h"

class Archive;

// The health of the player: out of 100. When nobody hits them for a while, it comes back little by little, but only to
// the half: the rest needs a first aid kit. A vest takes the shots first, until it is worn out.
class Health {
public:
    static constexpr float kFull = 100;
    static constexpr float kAlone = 50;  // what comes back without a first aid kit
    static constexpr float kVest = 75;   // what a new vest takes

    void update(float dt);
    void hurt(int damage, Vec3 from);
    void heal();         // all of it
    void rise(float left);  // somebody who was down
    void put_on_vest();  // a new one

    float left() const { return left_; }
    float vest() const { return vest_; }
    bool down() const { return left_ <= 0; }
    float pain() const { return pain_; }  // 1 just after a wound, then down to 0
    Vec3 from() const { return from_; }   // where the last shot came from
    int wounds() const { return wounds_; }  // since the beginning
    void sync(Archive& data);  // to copy it on another computer

private:
    float left_ = kFull;
    float vest_ = 0;
    float pain_ = 0;
    float calm_ = 0;  // seconds since the last wound
    Vec3 from_;
    int wounds_ = 0;
};

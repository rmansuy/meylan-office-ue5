#pragma once

// How the weapon moves in the hands: it swings with the steps and follows the eyes a little late.
// Only for the look: the shots always go where the eyes look.
class WeaponMotion {
public:
    // turn, look_up: how much the eyes turned, in radians. speed: on the floor, in metres per second;
    // 0 in the air or against a wall.
    void update(float turn, float look_up, float speed, float dt);

    float swing_x() const;  // metres, to the right
    float swing_y() const;  // metres, upwards
    // How far the weapon still is behind the eyes, in radians: more than 0 when they turned right, or up.
    float late_turn() const { return late_turn_; }
    float late_look() const { return late_look_; }

private:
    float steps_ = 0;     // angle: one turn for two steps
    float strength_ = 0;  // of the swing: 0 standing, 1 walking, a bit more when running
    float late_turn_ = 0, late_look_ = 0;
};

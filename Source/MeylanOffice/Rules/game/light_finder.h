#pragma once

#include <vector>

#include "game/level.h"
#include "game/room_light.h"

// Finds the lights of a level from its blocks: one for each block that glows like a lamp, and one for
// each patch of sunshine on the floors of the rooms that have lamps.
class LightFinder {
public:
    LightFinder(const Level& level, Vec3 to_sun);

    const std::vector<RoomLight>& lights() const { return lights_; }

private:
    void find_panels();
    void find_bounces(Vec3 to_sun);
    void find_room(RoomLight& light) const;  // the largest box without walls around a panel
    // How much a wall closes the strip just below the ceiling: 0 not at all, 1 fully.
    float closed(const std::vector<const Box*>& near_ceiling, float x0, float z0, float x1, float z1) const;
    float floor_under(float x, float y, float z) const;
    const std::vector<const Box*>& column(float x, float z) const;
    bool sunny(Vec3 point, Vec3 to_sun) const;

    const Level& level_;
    Vec3 origin_;  // of the columns
    int across_ = 0, along_ = 0;
    std::vector<std::vector<const Box*>> columns_;  // the solid boxes above each square metre
    std::vector<RoomLight> lights_;
};

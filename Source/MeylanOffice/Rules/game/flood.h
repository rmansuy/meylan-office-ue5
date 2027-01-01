#pragma once

#include <cstdint>
#include <vector>

#include "core/vec3.h"
#include "game/level.h"

// The water of the toilets, that overflow from the beginning of the game. It spreads on the floor
// around the walls and through the doors, slower and slower. It stops nobody.
class Flood {
public:
    struct Source {
        Vec3 base;   // of the toilet: in the middle, on the floor
        Vec3 size;   // before it is turned: its front looks east (+x)
        float yaw;   // radians, to the left

        Vec3 bowl() const;  // the middle of the water in it
    };
    // All that can be wet at the end. ways: for each corner, how far the water runs to come there, in metres.
    struct Mesh {
        std::vector<Vec3> places;
        std::vector<float> ways;
        std::vector<std::int32_t> triangles;
    };

    Flood() = default;
    explicit Flood(const Level& level);

    const std::vector<Source>& sources() const { return sources_; }
    const Mesh& mesh() const { return mesh_; }

    static float reach(float elapsed);  // how far the water has come, in metres, after these seconds
    bool wet(Vec3 feet, float elapsed) const;

private:
    // One floor of the building, seen from above, as squares.
    struct Storey {
        float height;
        int left, front, columns, rows;  // the first square, and how many
        std::vector<float> ways;         // at the corners; less than 0: never wet
        float way(int column, int row) const;
    };
    void spread(const Level& level, float height);
    void draw(const Storey& storey);

    std::vector<Source> sources_;
    std::vector<Storey> storeys_;
    Mesh mesh_;
};

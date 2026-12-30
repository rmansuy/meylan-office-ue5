#pragma once

#include <istream>
#include <map>
#include <string>
#include <vector>

#include "core/vec3.h"

// A straight block of the map, in metres and with the axes of the game.
struct MapBlock {
    Vec3 min, max;
    std::string material;  // without its folder: "office/wood" gives "wood"
};

// An object of the map: its properties, and its blocks if it has some.
struct MapEntity {
    std::map<std::string, std::string> properties;
    std::vector<MapBlock> blocks;

    std::string property(const std::string& name) const;  // empty if missing
};

// Reads the .map files of TrenchBroom (formats "Standard" and "Valve").
//
// In a map, Z is up, Y goes north and 64 units make one metre; in the game, Y is up and
// north is -Z. Only blocks aligned with the axes are accepted, as the collisions need.
class MapLoader {
public:
    MapLoader(std::istream& input, std::string name);  // the name is used in the errors

    std::vector<MapEntity> load();  // throws std::runtime_error, with the line

    static float metres(float units);

    // "x y z" in map units, as in the "origin" property, to a position in the game.
    static Vec3 position(const std::string& text);

private:
    struct Token {
        std::string text;
        bool quoted = false;
        int line = 0;
    };

    void read_tokens(std::istream& input);
    const Token& peek() const;
    Token next();
    bool next_is(const char* symbol) const;
    void expect(const char* symbol);
    float number();
    MapEntity entity();
    MapBlock block();
    [[noreturn]] void fail(int line, const std::string& message) const;

    std::string name_;
    std::vector<Token> tokens_;  // the last one is empty: end of the file
    std::size_t at_ = 0;
};

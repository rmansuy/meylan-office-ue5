#include "game/map_loader.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

constexpr float kUnitsPerMetre = 64;

Vec3 to_game(Vec3 p) { return Vec3{p.x, p.z, -p.y} * (1 / kUnitsPerMetre); }

}  // namespace

std::string MapEntity::property(const std::string& name) const {
    const auto found = properties.find(name);
    return found != properties.end() ? found->second : "";
}

MapLoader::MapLoader(std::istream& input, std::string name) : name_(std::move(name)) { read_tokens(input); }

std::vector<MapEntity> MapLoader::load() {
    std::vector<MapEntity> entities;
    at_ = 0;
    while (at_ + 1 < tokens_.size()) entities.push_back(entity());
    return entities;
}

float MapLoader::metres(float units) { return units / kUnitsPerMetre; }

Vec3 MapLoader::position(const std::string& text) {
    std::istringstream words(text);
    Vec3 p;
    if (!(words >> p.x >> p.y >> p.z)) throw std::runtime_error("not a position: \"" + text + "\"");
    return to_game(p);
}

// Words separated by spaces, "quoted texts" and // comments.
void MapLoader::read_tokens(std::istream& input) {
    std::string line;
    int number = 0;
    while (std::getline(input, line)) {
        ++number;
        std::size_t i = 0;
        while (i < line.size()) {
            if (std::isspace(static_cast<unsigned char>(line[i]))) {
                ++i;
            } else if (line.compare(i, 2, "//") == 0) {
                break;
            } else if (line[i] == '"') {
                const std::size_t end = line.find('"', i + 1);
                if (end == std::string::npos) fail(number, "missing closing quote");
                tokens_.push_back({line.substr(i + 1, end - i - 1), true, number});
                i = end + 1;
            } else {
                const std::size_t start = i;
                while (i < line.size() && !std::isspace(static_cast<unsigned char>(line[i]))) ++i;
                tokens_.push_back({line.substr(start, i - start), false, number});
            }
        }
    }
    tokens_.push_back({"", false, number});
}

const MapLoader::Token& MapLoader::peek() const { return tokens_[at_]; }

MapLoader::Token MapLoader::next() {
    if (at_ + 1 >= tokens_.size()) fail(peek().line, "unexpected end of file");
    return tokens_[at_++];
}

bool MapLoader::next_is(const char* symbol) const { return !peek().quoted && peek().text == symbol; }

void MapLoader::expect(const char* symbol) {
    if (!next_is(symbol)) fail(peek().line, std::string("expected ") + symbol + " instead of \"" + peek().text + "\"");
    ++at_;
}

float MapLoader::number() {
    const Token token = next();
    std::istringstream text(token.text);
    float value = 0;
    if (!(text >> value) || !text.eof()) fail(token.line, "expected a number instead of \"" + token.text + "\"");
    return value;
}

MapEntity MapLoader::entity() {
    MapEntity entity;
    expect("{");
    while (!next_is("}")) {
        if (next_is("{")) {
            entity.blocks.push_back(block());
            continue;
        }
        const Token key = next();
        const Token value = next();
        if (!key.quoted || !value.quoted) fail(key.line, "expected a \"name\" \"value\" pair");
        entity.properties[key.text] = value.text;
    }
    expect("}");
    return entity;
}

// A block is given by the planes of its faces, each plane by three of its points:
// ( x y z ) ( x y z ) ( x y z ) material, then how the texture is placed (not used).
MapBlock MapLoader::block() {
    const int line = peek().line;
    std::vector<float> sides[3];  // for each axis, where the faces cut it
    std::string material;

    expect("{");
    while (!next_is("}")) {
        Vec3 points[3];
        for (Vec3& p : points) {
            expect("(");
            p.x = number();
            p.y = number();
            p.z = number();
            expect(")");
            p = to_game(p);
        }
        int flat_axes = 0;
        for (int axis = 0; axis < 3; ++axis) {
            if (points[0][axis] != points[1][axis] || points[0][axis] != points[2][axis]) continue;
            sides[axis].push_back(points[0][axis]);
            ++flat_axes;
        }
        if (flat_axes != 1) fail(line, "this block is not straight: only blocks aligned with the axes are supported");

        std::string name = next().text;
        name = name.substr(name.rfind('/') + 1);
        if (!material.empty() && name != material)
            fail(line, "this block has several materials (" + material + ", " + name + "): only one is supported");
        material = name;
        while (!next_is("(") && !next_is("}")) next();
    }
    expect("}");

    MapBlock block;
    block.material = material;
    for (int axis = 0; axis < 3; ++axis) {
        if (sides[axis].size() != 2 || sides[axis][0] == sides[axis][1]) fail(line, "this block does not have 6 faces");
        block.min[axis] = std::min(sides[axis][0], sides[axis][1]);
        block.max[axis] = std::max(sides[axis][0], sides[axis][1]);
    }
    return block;
}

void MapLoader::fail(int line, const std::string& message) const {
    throw std::runtime_error(name_ + ":" + std::to_string(line) + ": " + message);
}

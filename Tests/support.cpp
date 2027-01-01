#include "support.h"

#include <cstdio>
#include <fstream>

namespace {

int failed = 0;

Level read_office() {
    const std::string path = "Tests/data/office.map";
    std::ifstream file(path);
    ModelLibrary models("Content/Data/models");
    return Level::build(MapLoader(file, path).load(), Materials::load("Content/Data/materials.txt"), &models);
}

}  // namespace

void check(bool good, const char* file, int line, const char* condition) {
    if (good) return;
    ++failed;
    std::printf("%s:%d: failed: %s\n", file, line, condition);
}

int failures() { return failed; }

const Level& office() {
    static const Level level = read_office();
    return level;
}

const Level& meylan() {
    static const Level level = Level::load("Content/Data/meylan.map");
    return level;
}

void play(Game& game, const Controls& controls, float seconds) {
    for (float t = 0; t < seconds; t += kStep) game.update(controls, kStep);
}

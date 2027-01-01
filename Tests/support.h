#pragma once

// What the tests of the rules share.

#include "game/game.h"

// Tells which condition is false, then goes on.
#define CHECK(condition) check(static_cast<bool>(condition), __FILE__, __LINE__, #condition)

void check(bool good, const char* file, int line, const char* condition);
int failures();

constexpr float kStep = 1.0f / 60;

const Level& office();  // a small one, without Lolo
const Level& meylan();  // the one of the game

void play(Game& game, const Controls& controls, float seconds);

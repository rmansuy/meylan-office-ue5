#pragma once

#include <vector>

#include "game/box.h"
#include "game/level.h"

// What stays in the frame of a window once it is broken: teeth of glass all around.
class BrokenPane {
public:
    explicit BrokenPane(const Box& pane);  // the same window always breaks in the same way

    const std::vector<ModelVertex>& triangles() const { return triangles_; }  // seen from both sides

private:
    std::vector<ModelVertex> triangles_;
};

#pragma once

#include "core/mat4.h"

// A part of something whose shape is a mesh of the engine, and where it is.
struct MeshPart {
    Mat4 placement;
    const char* mesh;  // from /Game: Cars/truck/SM_body
};

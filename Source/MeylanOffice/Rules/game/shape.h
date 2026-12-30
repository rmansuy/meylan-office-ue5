#pragma once

#include <optional>
#include <string>

// What is drawn in a block. Only for the look: the whole block stops the player and the shots.
// Round: a box with round edges. Tube: a cylinder open at both ends, like a mug or a ring.
// Cylinder, Tube and Cone stand along the side of the block that gives them the roundest
// section, upright when two sides are as good; the tip of a cone is up, or to the east or south.
enum class Shape { Box, Round, Cylinder, Tube, Sphere, Cone, Count };

const char* shape_name(Shape shape);
std::optional<Shape> shape_from(const std::string& name);

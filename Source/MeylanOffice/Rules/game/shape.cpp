#include "game/shape.h"

#include <iterator>

namespace {

constexpr const char* kNames[] = {"box", "round", "cylinder", "tube", "sphere", "cone"};
static_assert(std::size(kNames) == static_cast<std::size_t>(Shape::Count));

}  // namespace

const char* shape_name(Shape shape) { return kNames[static_cast<std::size_t>(shape)]; }

std::optional<Shape> shape_from(const std::string& name) {
    for (std::size_t i = 0; i < std::size(kNames); ++i)
        if (name == kNames[i]) return static_cast<Shape>(i);
    return std::nullopt;
}

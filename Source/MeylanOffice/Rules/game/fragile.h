#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "core/vec3.h"
#include "game/box.h"

// A thing of the building that breaks: a screen, a lamp, a chair, a mug...
struct Fragile {
    enum class Kind { Screen, Lamp, Rack, Plant, Chair, Desk, Cabinet, Sofa, Basin, Carton, Cup, Poster, Cable, Extinguisher, Gadget, Count };

    struct Spec {
        int strength;     // as the health of a hacker: what it takes before it breaks
        bool stays;       // broken, it is still there, but dark: a screen, a lamp
        bool carries;     // what stands on it falls with it
    };

    Kind kind = Kind::Cabinet;
    Box room;  // around all of it; its color is the one of its largest block
    std::vector<std::size_t> blocks;  // in Level::boxes: solid
    std::vector<std::size_t> decor;   // in Level::scenery: bullets go through
    std::optional<std::size_t> furniture;  // in Level::furniture

    static const Spec& spec(Kind kind);
    const Spec& spec() const { return spec(kind); }

    // From the "model" of a piece of furniture, if it has one, and the materials of its blocks. None: it never breaks.
    static std::optional<Kind> kind_of(bool furniture, const std::string& model, const std::vector<std::string>& materials);

    Vec3 middle() const { return (room.min + room.max) * 0.5f; }
    float away(Vec3 place) const;  // from its closest point
};

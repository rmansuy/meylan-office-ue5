#include "game/fragile.h"

#include <algorithm>
#include <cmath>
#include <iterator>

const Fragile::Spec& Fragile::spec(Kind kind) {
    static constexpr Spec kSpecs[] = {
        {1, true, false},     // Screen
        {1, true, false},     // Lamp
        {60, true, false},    // Rack
        {20, false, false},   // Plant
        {70, false, false},   // Chair
        {220, false, true},   // Desk
        {260, false, true},   // Cabinet
        {260, false, false},  // Sofa
        {90, false, false},   // Basin
        {60, false, true},    // Carton
        {1, false, false},    // Cup
        {45, false, false},   // Poster
        {40, false, false},   // Cable
        {1, false, false},    // Extinguisher
        {1, false, false},    // Gadget
    };
    static_assert(std::size(kSpecs) == static_cast<std::size_t>(Kind::Count));
    return kSpecs[static_cast<std::size_t>(kind)];
}

std::optional<Fragile::Kind> Fragile::kind_of(bool furniture, const std::string& model, const std::vector<std::string>& materials) {
    const auto some = [&](const char* start) { return std::any_of(materials.begin(), materials.end(), [&](const std::string& name) { return name.starts_with(start); }); };
    if (model == "clock" || model == "camera") return Kind::Gadget;
    if (model == "stationery") return Kind::Cup;
    if (!furniture) {
        if (some("mug_")) return Kind::Cup;
        if (some("poster_")) return Kind::Poster;
        if (some("extinguisher")) return Kind::Extinguisher;
        if (some("cable")) return Kind::Cable;
        return {};
    }
    if (model == "pottedPlant") return Kind::Plant;
    if (model == "chairDesk" || model == "chairCushion") return Kind::Chair;
    if (model == "desk" || model == "table" || model == "tableCoffee") return Kind::Desk;
    if (model == "loungeSofa") return Kind::Sofa;
    if (model == "toilet" || model == "bathroomSink") return Kind::Basin;
    if (model == "monitor" || model == "tv") return Kind::Screen;
    if (model == "serverRack") return Kind::Rack;
    if (!model.empty()) return Kind::Cabinet;
    if (some("screen_")) return Kind::Screen;
    if (some("led")) return Kind::Rack;
    if (some("pot")) return Kind::Plant;
    if (std::all_of(materials.begin(), materials.end(), [](const std::string& name) { return name == "cardboard"; })) return Kind::Carton;
    return Kind::Cabinet;
}

float Fragile::away(Vec3 place) const {
    Vec3 way;
    for (int axis = 0; axis < 3; ++axis) way[axis] = place[axis] - std::clamp(place[axis], room.min[axis], room.max[axis]);
    return std::sqrt(dot(way, way));
}

#include "game/level.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <numbers>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

#include "core/file_path.h"
#include "game/building.h"

namespace {

constexpr float kBevel = 0.012f;  // of the edges of the furniture

// Angles of a map: in degrees, 0 looks east and 90 north. In the game, yaw 0 looks north
// and grows to the right.
float yaw_from(const std::string& angle) {
    float degrees = 0;
    std::istringstream(angle) >> degrees;  // no angle: 0
    return (90 - degrees) * std::numbers::pi_v<float> / 180;
}

// A text on the floor. In the map, \n starts a new line.
Label label_from(const MapEntity& entity) {
    Label label;
    label.text = entity.property("text");
    for (std::size_t at; (at = label.text.find("\\n")) != std::string::npos;) label.text.replace(at, 2, "\n");
    label.position = MapLoader::position(entity.property("origin"));
    label.yaw = yaw_from(entity.property("angle"));
    float units = 0;
    std::istringstream(entity.property("size")) >> units;
    label.size = MapLoader::metres(units);
    std::istringstream(entity.property("color")) >> label.color.x >> label.color.y >> label.color.z;
    if (label.text.empty() || label.size <= 0) throw std::runtime_error("a floor_text needs a text and a size");
    return label;
}

// Around the blocks of the entity, its front turned to "angle" (0, 90, 180 or 270: east, north, west or
// south). A "height" replaces the one of the blocks.
// What a model does not replace: what is lit, on a screen or a server, and the keyboard in front of it.
bool beside_model(const std::string& material, const Materials& materials) { return material == "keyboard" || materials.find(material).surface.glow != Glow::None; }

ModelPlace place_of(const std::string& name, const MapEntity& entity, const Materials& materials) {
    std::vector<MapBlock> replaced;
    for (const MapBlock& block : entity.blocks)
        if (!beside_model(block.material, materials)) replaced.push_back(block);
    if (replaced.empty()) throw std::runtime_error("\"" + name + "\" needs blocks: they are what is solid");
    Vec3 low = replaced[0].min, high = replaced[0].max;
    for (const MapBlock& block : replaced)
        for (int axis = 0; axis < 3; ++axis) {
            low[axis] = std::min(low[axis], block.min[axis]);
            high[axis] = std::max(high[axis], block.max[axis]);
        }
    float degrees = 0, height = 0;
    std::istringstream(entity.property("angle")) >> degrees;
    std::istringstream(entity.property("height")) >> height;
    const int quarters = ((static_cast<int>(std::lround(degrees / 90)) % 4) + 4) % 4;
    if (std::abs(degrees - 90 * std::round(degrees / 90)) > 0.5f) throw std::runtime_error("the angle of a model is 0, 90, 180 or 270");
    Vec3 room = high - low;
    if (height > 0) room.y = MapLoader::metres(height);
    ModelPlace place;
    place.name = name;
    place.base = {(low.x + high.x) / 2, low.y, (low.z + high.z) / 2};
    place.size = quarters % 2 == 1 ? Vec3{room.z, room.y, room.x} : room;
    place.yaw = static_cast<float>(quarters) * 1.5707963f;
    place.color = materials.find(replaced[0].material).color;
    return place;
}

// Draws a model in place of the blocks of a piece of furniture: stretched to fill the box around them.
void add_model(Level& level, const Model& model, const MapEntity& entity, const Materials& materials) {
    ModelPlace place = place_of(entity.property("model"), entity, materials);
    const int quarters = static_cast<int>(std::lround(place.yaw / 1.5707963f));
    constexpr float kCos[] = {1, 0, -1, 0}, kSin[] = {0, 1, 0, -1};
    const float c = kCos[quarters], s = kSin[quarters];
    const Vec3 scale{place.size.x / model.size.x, place.size.y / model.size.y, place.size.z / model.size.z};
    // North is -z: a quarter turn to the left takes +x there.
    const auto turned = [&](Vec3 v) { return Vec3{v.x * c + v.z * s, v.y, v.z * c - v.x * s}; };

    std::vector<Material> paints;
    for (const std::string& name : model.materials) {
        const std::string other = entity.property("material." + name);  // another color for this one
        paints.push_back(materials.find(other.empty() ? "model_" + name : other));
    }
    const Vec3 base = place.base;
    place.first = level.models.size();
    place.count = model.corners.size();
    level.furniture.push_back(place);
    for (const Model::Corner& corner : model.corners) {
        const Vec3 p = corner.position, n = corner.normal;
        const Material& paint = paints[corner.material];
        level.models.push_back({base + turned({p.x * scale.x, p.y * scale.y, p.z * scale.z}),
                                normalize(turned({n.x / scale.x, n.y / scale.y, n.z / scale.z})), paint.color, paint.surface});
    }
}

// Things that only have a fine model, those of the engine: nothing else can be drawn in their place.
bool only_fine(const std::string& model) {
    static const std::set<std::string> kNames{"clock", "camera", "extinguisher", "stationery", "drawers", "monitor", "serverRack", "tv"};
    return kNames.contains(model);
}

// A lantern on a pole.
void add_street_lamp(Level& level, Vec3 foot, float height, const Materials& materials) {
    constexpr float kBulb = 0.84f, kPole = 0.10f;  // compared with the height; metres
    const Material dark = materials.find("dark_round"), lamp = materials.find("lamp");
    Box pole{foot - Vec3{kPole, 0, kPole}, foot + Vec3{kPole, height, kPole}, dark.color, false, dark.surface};
    pole.hidden = true;
    level.outside.push_back(pole);
    level.outdoors.push_back({"street_lamp", foot, {2 * kPole, height, 2 * kPole}, 0, 0, 0, dark.color});
    const Vec3 bulb = foot + Vec3{0, height * kBulb, 0}, half{0.05f, 0.07f, 0.05f};
    level.night_lights.push_back({bulb - half, bulb + half, lamp.color, false, lamp.surface});
    level.street_lamps.push_back(bulb);
}

// The blocks added from first on, by one entity.
void add_fragile(Level& level, Fragile::Kind kind, bool solid, std::size_t first, std::optional<std::size_t> furniture) {
    const std::vector<Box>& boxes = solid ? level.boxes : level.scenery;
    Fragile fragile{kind, boxes[first], {}, {}, furniture};
    float largest = 0;
    for (std::size_t i = first; i < boxes.size(); ++i) {
        (solid ? fragile.blocks : fragile.decor).push_back(i);
        for (int axis = 0; axis < 3; ++axis) {
            fragile.room.min[axis] = std::min(fragile.room.min[axis], boxes[i].min[axis]);
            fragile.room.max[axis] = std::max(fragile.room.max[axis], boxes[i].max[axis]);
        }
        const Vec3 size = boxes[i].max - boxes[i].min;
        if (const float room = size.x * size.y * size.z; room > largest) {
            largest = room;
            fragile.room.color = boxes[i].color;
        }
    }
    level.fragiles.push_back(fragile);
}

}  // namespace

namespace {

// Git may write the ends of the lines in another way on Windows: they do not count.
std::uint32_t fingerprint_of(const std::string& path) {
    std::ifstream file(file_path(path), std::ios::binary);
    std::uint32_t hash = 2166136261u;
    for (char letter; file.get(letter);)
        if (letter != '\r') hash = (hash ^ static_cast<unsigned char>(letter)) * 16777619u;
    return hash;
}

}  // namespace

Level Level::load(const std::string& path) {
    std::ifstream file(file_path(path));
    if (!file) throw std::runtime_error("cannot open " + path);
    const std::string folder = path.substr(0, path.find_last_of("/\\") + 1);
    const auto entities = MapLoader(file, path).load();
    const auto materials = Materials::load(folder + "materials.txt");
    try {
        ModelLibrary models(folder + "models");
        Level level = build(entities, materials, &models);
        level.fingerprint = fingerprint_of(path);
        return level;
    } catch (const std::exception& error) {
        throw std::runtime_error(path + ": " + error.what());
    }
}

Level Level::build(const std::vector<MapEntity>& entities, const Materials& materials, ModelLibrary* models) {
    Level level;
    int starts = 0;
    std::map<int, Vec3> truck_path;  // by step
    for (const MapEntity& entity : entities) {
        const std::string kind = entity.property("classname");
        // Blocks are solid wherever they are, in the world itself, a group or a layer, but not the scenery.
        std::vector<Box>& boxes = kind == "scenery" ? level.scenery : kind == "outside" ? level.outside : kind == "walk_area" ? level.walk_areas : level.boxes;
        const std::string model = kind == "furniture" || kind == "scenery" ? entity.property("model") : "";
        if (only_fine(model)) {
            level.furniture.push_back(place_of(model, entity, materials));
        } else if (!model.empty()) {
            if (!models) throw std::runtime_error("no folder to find the model \"" + model + "\" in");
            add_model(level, models->find(model), entity, materials);
        }
        // "looks": what to draw in place of these blocks; "none" when it is drawn with others.
        const std::string looks = kind == "outside" || kind == "scenery" ? entity.property("looks") : "";
        if (looks == "building") {
            const ModelPlace place = place_of(looks, entity, materials);
            const int front = static_cast<int>(std::lround(place.yaw / 1.5707963f));
            const Vec3 size = front % 2 == 1 ? Vec3{place.size.z, place.size.y, place.size.x} : place.size;
            const Building building(place.base, size, front, place.color, Building::style(entity.property("style")));
            boxes.insert(boxes.end(), building.blocks().begin(), building.blocks().end());
            level.night_lights.insert(level.night_lights.end(), building.lit().begin(), building.lit().end());
        } else if (!looks.empty() && looks != "none") level.outdoors.push_back(place_of(looks, entity, materials));
        const std::size_t first = boxes.size();
        std::vector<std::string> names;
        for (const MapBlock& block : entity.blocks) {
            names.push_back(block.material);
            const Material material = materials.find(block.material);
            const Vec3 size = block.max - block.min;
            const float thinnest = std::min({size.x, size.y, size.z});
            float bevel = 0;
            if (material.shape == Shape::Round) bevel = Box{block.min, block.max, material.color}.rounded(material.round).bevel;
            else if (material.shape == Shape::Box && kind == "furniture") bevel = std::min(kBevel, thinnest / 4);
            boxes.push_back({block.min, block.max, material.color, material.tiled, material.surface, material.glass,
                             material.panels, bevel, material.shape, (!model.empty() && !beside_model(block.material, materials)) || !looks.empty()});
        }
        if ((kind == "furniture" || kind == "scenery") && boxes.size() > first) {
            if (const auto breaks = Fragile::kind_of(kind == "furniture", model, names))
                add_fragile(level, *breaks, kind == "furniture", first, model.empty() ? std::nullopt : std::optional(level.furniture.size() - 1));
        } else if (&boxes == &level.boxes) {
            for (std::size_t i = first; i < boxes.size(); ++i) {
                if (boxes[i].surface.glow != Glow::Lamp) continue;
                Fragile lamp{};
                lamp.kind = Fragile::Kind::Lamp;
                lamp.room = boxes[i];
                lamp.blocks.push_back(i);
                level.fragiles.push_back(lamp);
            }
        }
        if (kind == "info_player_start") {
            level.player_start = MapLoader::position(entity.property("origin"));
            level.player_yaw = yaw_from(entity.property("angle"));
            float drop = 0;
            std::istringstream(entity.property("drop")) >> drop;
            level.player_drop = MapLoader::metres(drop);
            ++starts;
        } else if (kind == "lolo") {
            level.lolo = MapLoader::position(entity.property("origin"));
            level.lolo_yaw = yaw_from(entity.property("angle"));
        } else if (kind == "hiding_place") {
            level.hiding_places.push_back(MapLoader::position(entity.property("origin")));
        } else if (kind == "back_door") {
            level.back_door = MapLoader::position(entity.property("origin"));
        } else if (kind == "axe") {
            const std::string owner = entity.property("owner");
            if (!owner.empty() && owner != "lolo") throw std::runtime_error("the \"owner\" of an axe is lolo, or nobody");
            std::optional<AxePlace>& axe = owner == "lolo" ? level.lolo_axe : level.axe;
            if (axe) throw std::runtime_error("the map has two axes for the same person");
            axe = AxePlace{MapLoader::position(entity.property("origin")), yaw_from(entity.property("angle"))};
        } else if (kind == "pickup") {
            constexpr std::array<const char*, static_cast<std::size_t>(PickupKind::Count)> kNames{"first_aid", "ammo", "vest", "grenades", "shotgun", "machine_gun", "axe"};
            const std::string item = entity.property("item");
            const auto found = std::find(kNames.begin(), kNames.end(), item);
            if (found == kNames.end() || item == "axe") throw std::runtime_error("a pickup needs an \"item\": first_aid, ammo, vest, grenades, shotgun or machine_gun, not \"" + item + "\"");
            const auto what = static_cast<PickupKind>(found - kNames.begin());
            (what < PickupKind::Shotgun ? level.pickups : level.weapons).push_back({what, MapLoader::position(entity.property("origin")), yaw_from(entity.property("angle"))});
        } else if (kind == "truck_path") {
            int step = 0;
            std::istringstream(entity.property("step")) >> step;
            if (!truck_path.emplace(step, MapLoader::position(entity.property("origin"))).second)
                throw std::runtime_error("two truck_path have the same \"step\"");
        } else if (kind == "landscape") {
            float flat = 0;
            std::istringstream(entity.property("flat")) >> flat;
            if (flat < 64) throw std::runtime_error("a landscape needs \"flat\": how far the ground stays flat, at least 64");
            level.land.emplace(MapLoader::position(entity.property("origin")), MapLoader::metres(flat));
        } else if (kind == "street_lamp") {
            float height = 0;
            std::istringstream(entity.property("height")) >> height;
            if (height < 128) throw std::runtime_error("a street_lamp needs a \"height\" of at least 128");
            add_street_lamp(level, MapLoader::position(entity.property("origin")), MapLoader::metres(height), materials);
        } else if (kind == "floor_text") {
            level.labels.push_back(label_from(entity));
        }
    }
    if (starts != 1) throw std::runtime_error("the map needs exactly one info_player_start");
    for (const auto& [step, place] : truck_path) level.truck_path.push_back(place);
    if (level.lolo.has_value() != !level.truck_path.empty())
        throw std::runtime_error("lolo and truck_path go together: the map has only one of them");
    return level;
}

std::vector<Box> Level::solids() const {
    std::vector<Box> all = boxes;
    all.insert(all.end(), outside.begin(), outside.end());
    return all;
}

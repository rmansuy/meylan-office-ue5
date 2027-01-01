#include "game/materials.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

#include "core/file_path.h"

namespace {

// "tiled", "panels", "glass", "rough=0.8", "metal=1", "relief=wood", "glow=lamp" or "poster=alps"; false if it is none of them.
bool read_option(const std::string& option, Material& material) {
    if (option == "tiled") return material.tiled = true;
    if (option == "panels") return material.panels = true;
    if (option == "glass") return material.glass = true;
    const std::size_t equal = option.find('=');
    if (equal == std::string::npos) return false;
    const std::string name = option.substr(0, equal), value = option.substr(equal + 1);
    if (name == "relief") {
        const auto relief = relief_from(value);
        if (relief) material.surface.relief = *relief;
        return relief.has_value();
    }
    if (name == "shape") {
        const auto shape = shape_from(value);
        if (shape) material.shape = *shape;
        return shape.has_value() && shape != Shape::Round;  // a round box is asked with its radius: round=0.05
    }
    if (name == "poster") {
        const auto poster = poster_from(value);
        if (poster) material.surface.poster = *poster;
        return poster.has_value();
    }
    if (name == "glow") {
        const auto glow = glow_from(value);
        if (glow) material.surface.glow = *glow;
        return glow.has_value();
    }
    float number = -1;
    std::istringstream digits(value);
    if (!(digits >> number) || !digits.eof() || number < 0 || number > 1) return false;
    if (name == "rough") material.surface.roughness = number;
    else if (name == "metal") material.surface.metallic = number;
    else if (name == "round") {
        material.shape = Shape::Round;
        material.round = number;
    }
    else return false;
    return true;
}

}  // namespace

Materials Materials::load(const std::string& path) {
    std::ifstream file(file_path(path));
    if (!file) throw std::runtime_error("cannot open " + path);

    Materials materials;
    std::string line;
    for (int number = 1; std::getline(file, line); ++number) {
        std::istringstream words(line);
        std::string name, option;
        if (!(words >> name) || name[0] == '#') continue;
        Material material;
        Vec3& c = material.color;
        bool right = static_cast<bool>(words >> c.x >> c.y >> c.z);
        while (right && words >> option) right = read_option(option, material);
        if (!right)
            throw std::runtime_error(path + ":" + std::to_string(number) +
                                     ": expected: name red green blue [tiled] [panels] [glass] [rough=0.8] [metal=0] [relief=wood] [glow=lamp] [poster=alps] [shape=cylinder] [round=0.05]");
        materials.by_name_[name] = material;
    }
    return materials;
}

Material Materials::find(const std::string& name) const {
    const auto found = by_name_.find(name);
    return found != by_name_.end() ? found->second : Material{{1.0f, 0.0f, 0.8f}};
}

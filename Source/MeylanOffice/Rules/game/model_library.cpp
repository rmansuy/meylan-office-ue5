#include "game/model_library.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include "core/file_path.h"

const Model& ModelLibrary::find(const std::string& name) {
    const auto found = models_.find(name);
    if (found != models_.end()) return found->second;
    // A name comes from a map: it must not lead out of the folder.
    if (name.empty() || name.find_first_of("/\\.") != std::string::npos) throw std::runtime_error("no model is named \"" + name + "\"");
    return models_[name] = read(folder_ + "/" + name + ".obj");
}

Model ModelLibrary::read(const std::string& path) {
    std::ifstream file(file_path(path));
    if (!file) throw std::runtime_error("cannot open the model " + path);
    Model model;
    std::vector<Vec3> positions, normals;
    std::size_t material = 0;
    std::string line;
    const auto wrong = [&](int number) { return std::runtime_error(path + ":" + std::to_string(number) + ": cannot read this line"); };
    for (int number = 1; std::getline(file, line); ++number) {
        std::istringstream words(line);
        std::string kind;
        words >> kind;
        if (kind == "v" || kind == "vn") {
            Vec3 v;
            if (!(words >> v.x >> v.y >> v.z)) throw wrong(number);
            (kind == "v" ? positions : normals).push_back(v);
        } else if (kind == "usemtl") {
            std::string name;
            words >> name;
            const auto known = std::find(model.materials.begin(), model.materials.end(), name);
            material = static_cast<std::size_t>(known - model.materials.begin());
            if (known == model.materials.end()) model.materials.push_back(name);
        } else if (kind == "f") {
            if (model.materials.empty()) model.materials.push_back("white");
            for (int i = 0; i < 3; ++i) {
                std::size_t position = 0, normal = 0;
                char slash = 0;
                if (!(words >> position >> slash >> slash >> normal) || position < 1 || position > positions.size() ||
                    normal < 1 || normal > normals.size())
                    throw wrong(number);
                model.corners.push_back({positions[position - 1], normals[normal - 1], material});
            }
        }
    }
    if (model.corners.empty()) throw std::runtime_error(path + ": no triangle");
    Vec3 low = positions[0], high = positions[0];
    for (const Model::Corner& corner : model.corners)
        for (int axis = 0; axis < 3; ++axis) {
            low[axis] = std::min(low[axis], corner.position[axis]);
            high[axis] = std::max(high[axis], corner.position[axis]);
        }
    model.size = high - low;
    if (std::min({model.size.x, model.size.y, model.size.z}) <= 0) throw std::runtime_error(path + ": a flat model");
    return model;
}

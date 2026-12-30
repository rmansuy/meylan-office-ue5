#pragma once

#include <map>
#include <string>
#include <vector>

#include "core/vec3.h"

// A piece of furniture made of triangles. Its front looks east (+x), its middle is at x = z = 0
// and it stands on y = 0.
struct Model {
    struct Corner {
        Vec3 position, normal;
        std::size_t material;  // in "materials"
    };
    std::vector<Corner> corners;  // three for each triangle
    std::vector<std::string> materials;
    Vec3 size;
};

// The models of a folder, read when they are first asked for: "<folder>/<name>.obj", with only
// the lines v, vn, usemtl and f (as "corner//normal").
class ModelLibrary {
public:
    explicit ModelLibrary(std::string folder) : folder_(std::move(folder)) {}

    const Model& find(const std::string& name);  // throws std::runtime_error

private:
    static Model read(const std::string& path);

    std::string folder_;
    std::map<std::string, Model> models_;
};

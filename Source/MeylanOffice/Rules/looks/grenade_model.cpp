#include "looks/grenade_model.h"

#include <cmath>

#include "looks/sculpture.h"

namespace {

using Paint = Sculpture::Paint;
using Triangles = std::shared_ptr<const std::vector<ModelVertex>>;

constexpr Paint kGreen{{0.10f, 0.15f, 0.05f}, {0.55f, 0.1f}};
constexpr Paint kYellow{{0.75f, 0.55f, 0.05f}, {0.5f, 0}};
constexpr Paint kSteel{{0.55f, 0.56f, 0.58f}, {0.3f, 0.9f}};

// Lying along the x axis: the body, a yellow ring, then the cap and its lever.
Triangles made() {
    Sculpture shape;
    std::vector<Sculpture::Point> body;
    for (int i = 0; i <= 12; ++i) {
        const float angle = 3.1415927f * static_cast<float>(i) / 12;
        body.push_back({-0.045f * std::cos(angle), 0.034f * std::pow(std::sin(angle), 0.7f)});
    }
    shape.turn(body, {}, kGreen, 20);
    shape.turn({{-0.004f, 0.0335f}, {-0.004f, 0.0355f}, {0.004f, 0.0355f}, {0.004f, 0.0335f}}, {0.020f, 0, 0}, kYellow, 20);
    shape.turn({{0, 0}, {0, 0.013f}, {0.022f, 0.012f}, {0.022f, 0}}, {0.040f, 0, 0}, kSteel, 14);
    shape.pipe({{0.058f, 0.010f, 0}, {0.045f, 0.026f, 0}, {0.010f, 0.040f, 0}, {-0.030f, 0.036f, 0}}, 0.004f, kSteel);
    return std::make_shared<const std::vector<ModelVertex>>(shape.triangles());
}

}  // namespace

GrenadeModel::GrenadeModel(const Grenades& grenades) {
    static const Triangles shape = made();
    for (const Grenades::Grenade& grenade : grenades.flying())
        parts_.push_back({translation(grenade.place) * rotation_y(std::atan2(grenade.speed.x, grenade.speed.z)) * rotation_x(grenade.turned), {}, shape});
}

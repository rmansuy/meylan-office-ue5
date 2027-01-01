#include "looks/grenade_model.h"

#include <cmath>

GrenadeModel::GrenadeModel(const Grenades& grenades) {
    for (const Grenades::Grenade& grenade : grenades.flying())
        parts_.push_back({translation(grenade.place) * rotation_y(std::atan2(grenade.speed.x, grenade.speed.z)) * rotation_x(grenade.turned), "Arsenal/grenade/SM_grenade"});
}

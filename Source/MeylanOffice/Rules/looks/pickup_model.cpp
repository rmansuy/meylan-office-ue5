#include "looks/pickup_model.h"

namespace {

constexpr float kGrenadeHigh = 0.045f;  // from the ground to its middle
constexpr float kLying = 1.5707963f;

}  // namespace

PickupModel::PickupModel(const Pickups& pickups) {
    for (std::size_t i = 0; i < pickups.places().size(); ++i) {
        if (!pickups.there(i)) continue;
        const PickupPlace& item = pickups.places()[i];
        const Mat4 place = translation(item.base) * rotation_y(item.yaw);
        switch (item.kind) {
        case PickupKind::FirstAid: parts_.push_back({place, "Pickups/first_aid/SM_first_aid"}); break;
        case PickupKind::Ammo: parts_.push_back({place, "Pickups/ammo/SM_ammo"}); break;
        case PickupKind::Vest: parts_.push_back({place, "Pickups/vest/SM_vest"}); break;
        case PickupKind::Grenades:  // two of them, lying on their side
            for (int n = 0; n < Grenades::kInBox; ++n) {
                const float side = n == 0 ? -1.0f : 1.0f;
                parts_.push_back({place * translation({0.07f * side, kGrenadeHigh, 0.02f * side}) * rotation_y(0.6f * side) * rotation_x(kLying), "Arsenal/grenade/SM_grenade"});
            }
            break;
        case PickupKind::Count: break;
        }
    }
}

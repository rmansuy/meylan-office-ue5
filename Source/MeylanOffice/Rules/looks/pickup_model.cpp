#include "looks/pickup_model.h"

#include "looks/machine_gun_model.h"
#include "looks/shotgun_model.h"

namespace {

constexpr float kGrenadeHigh = 0.045f;  // from the ground to its middle
constexpr float kLying = 1.5707963f;
constexpr float kShotgunHigh = 0.03f;
constexpr float kMachineGunHigh = 0.3f;  // on its motor: the end of the belt is in the floor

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
        case PickupKind::Shotgun:  // on its side
            for (const ShotgunModel model(0); const MeshPart& part : model.parts()) parts_.push_back({place * translation({0, kShotgunHigh, 0}) * rotation_z(kLying) * part.placement, part.mesh});
            break;
        case PickupKind::MachineGun:
            for (const MachineGunModel model(0); const MeshPart& part : model.parts()) parts_.push_back({place * translation({0, kMachineGunHigh, 0}) * part.placement, part.mesh});
            break;
        case PickupKind::Axe:  // with the other axe, see AxeModel
        case PickupKind::Count: break;
        }
    }
}

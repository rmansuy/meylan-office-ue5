#include "game/hacker_gun.h"

#include <array>

namespace {

constexpr HackerGun kPistol{WeaponKind::Pistol, 20, 0.8f, 2, 0.35f, 1.6f, 3.0f, 1, 0.055f, 14};
constexpr std::array<HackerGun, static_cast<std::size_t>(HackerKind::Count)> kGuns{{
    kPistol,
    kPistol,
    {WeaponKind::Shotgun, 11, 0.9f, 1, 0, 2.0f, 3.2f, 7, 0.11f, 8},
    {WeaponKind::MachineGun, 22, 1.1f, 14, 0.085f, 2.2f, 3.6f, 1, 0.07f, 6},
}};

}  // namespace

const HackerGun& HackerGun::of(HackerKind kind) { return kGuns[static_cast<std::size_t>(kind)]; }

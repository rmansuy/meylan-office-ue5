#include "game/hacker_spec.h"

#include <array>

namespace {

// One bullet of the pistol takes 50, or 100 in the head; a shot of the shotgun up to 162, and
// the machine gun about 360 each second.
constexpr std::array<HackerSpec, static_cast<std::size_t>(HackerKind::Count)> kSpecs{{
    {"HACKER", 100, 1, 1, 1.2f, 1.7f, 1, 100, 0.35f, 0.9f},
    {"SCRIPT KIDDIE", 50, 1.45f, 0.92f, 1.6f, 1.5f, 1.3f, 50, 0.25f, 0.6f},
    {"FIREWALL", 280, 0.78f, 1.13f, 0.9f, 1.8f, 0.4f, 150, 0.6f, 0.4f},
    {"THE ROOT", 1300, 0.85f, 1.2f, 0.8f, 1.5f, 0, 300, 0.7f, 0},
}};

}  // namespace

const HackerSpec& HackerSpec::of(HackerKind kind) { return kSpecs[static_cast<std::size_t>(kind)]; }

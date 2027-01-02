#include "looks/character_model.h"

#include <numbers>

namespace {

constexpr float kQuarterTurn = std::numbers::pi_v<float> / 2;
constexpr float kLoloScale = 0.78f;  // smaller than the others

constexpr Vec3 kShadow{0.03f, 0.03f, 0.04f};
constexpr Vec3 kGlow{0.25f, 1.00f, 0.35f};  // of a terminal
constexpr Vec3 kWhite{0.88f, 0.88f, 0.86f};

}  // namespace

void CharacterModel::add(Vec3 center, Vec3 size, Vec3 color, Surface surface, float round) {
    const Box box{center - size * 0.5f, center + size * 0.5f, color, false, surface};
    boxes_.push_back(round > 0 ? box.rounded(round) : box);
}

void CharacterModel::wear(Vec3 center, Vec3 size, Vec3 color, Surface surface, float round) {
    boxes_.swap(chest_);
    add(center, size, color, surface, round);
    boxes_.swap(chest_);
}

CharacterModel CharacterModel::player(bool rescuer) {
    CharacterModel model;
    const Vec3 shell = rescuer ? Vec3{0.75f, 0.75f, 0.72f} : Vec3{0.03f, 0.03f, 0.034f}, stripes = rescuer ? Vec3{0.80f, 0.16f, 0.01f} : Vec3{0.34f, 0.015f, 0.012f};
    constexpr Surface kLacquer{0.12f, 0.3f};
    model.add({0, 1.705f, -0.015f}, {0.262f, 0.285f, 0.315f}, shell, kLacquer, 0.125f);
    model.add({0, 1.700f, -0.060f}, {0.240f, 0.105f, 0.240f}, {0.05f, 0.07f, 0.09f}, {0.05f, 0.6f}, 0.050f);  // the visor
    model.add({0, 1.615f, -0.070f}, {0.200f, 0.100f, 0.215f}, shell, kLacquer, 0.048f);                     // the chin
    for (float side : {-1.0f, 1.0f}) model.add({side * 0.030f, 1.720f, -0.015f}, {0.022f, 0.262f, 0.318f}, stripes, kLacquer, 0.010f);
    return model;
}

CharacterModel CharacterModel::hacker(HackerKind kind) {
    CharacterModel model;
    if (kind == HackerKind::Boss) model.dress_boss();
    else if (kind == HackerKind::Runner) {
        // Headphones.
        for (float side : {-1.0f, 1.0f}) model.add({side * 0.093f, 1.665f, 0.0f}, {0.045f, 0.085f, 0.075f}, kShadow, {0.3f, 0.2f}, 0.02f);
    } else if (kind == HackerKind::Regular) model.add_eyes(kGlow);
    return model;
}

void CharacterModel::add_eyes(Vec3 color) {
    for (float side : {-1.0f, 1.0f}) add({side * 0.032f, 1.68f, -0.105f}, {0.030f, 0.010f, 0.012f}, color);
}

// A white mask that smiles, a crown, and the golden logo of the gang.
void CharacterModel::dress_boss() {
    constexpr Vec3 kGold{1.00f, 0.70f, 0.22f}, kRed{1.00f, 0.06f, 0.03f};
    constexpr Surface kShiny{0.22f, 0.9f};
    add({0, 1.655f, -0.110f}, {0.170f, 0.225f, 0.090f}, kWhite, {0.25f, 0}, 0.040f);
    for (float side : {-1.0f, 1.0f}) {
        add({side * 0.036f, 1.690f, -0.153f}, {0.048f, 0.020f, 0.010f}, kShadow, {}, 0.004f);
        add({side * 0.036f, 1.689f, -0.158f}, {0.020f, 0.012f, 0.006f}, kRed);
        add({side * 0.036f, 1.716f, -0.152f}, {0.050f, 0.007f, 0.008f}, kShadow);
        add({side * 0.041f, 1.616f, -0.151f}, {0.010f, 0.025f, 0.009f}, kShadow);  // corners of the smile
    }
    add({0, 1.604f, -0.152f}, {0.082f, 0.009f, 0.009f}, kShadow);
    add({0, 1.654f, -0.158f}, {0.020f, 0.045f, 0.018f}, kWhite, {0.25f, 0}, 0.007f);
    // The crown: a ring, with a point at each corner and on each side.
    constexpr float kHalf = 0.094f, kMiddle = 0.012f;
    for (float side : {-1.0f, 1.0f}) {
        add({side * kHalf, 1.800f, kMiddle}, {0.014f, 0.045f, 0.196f}, kGold, kShiny, 0.005f);
        add({0, 1.800f, kMiddle + side * kHalf}, {0.196f, 0.045f, 0.014f}, kGold, kShiny, 0.005f);
    }
    for (int x = -1; x <= 1; ++x)
        for (int z = -1; z <= 1; ++z) {
            if (x == 0 && z == 0) continue;
            const Vec3 at{kHalf * static_cast<float>(x), 1.842f, kMiddle + kHalf * static_cast<float>(z)};
            add(at, {0.022f, 0.065f, 0.022f}, kGold, kShiny, 0.007f);
            add(at + Vec3{0, 0.040f, 0}, {0.026f, 0.026f, 0.026f}, x == 0 || z == 0 ? kRed : kGold, kShiny, 0.0115f);
        }

    // On the chest: a chain and ">_".
    for (float side : {-1.0f, 1.0f})
        for (int i = 0; i < 7; ++i)
            wear({side * (0.082f - 0.011f * static_cast<float>(i)), 1.455f - 0.029f * static_cast<float>(i), -0.098f - 0.0065f * static_cast<float>(i)},
                 {0.017f, 0.030f, 0.013f}, kGold, kShiny, 0.006f);
    wear({0, 1.225f, -0.150f}, {0.105f, 0.080f, 0.014f}, kGold, kShiny, 0.006f);
    // Seen from the front, the left is at +x.
    for (int i = 0; i < 3; ++i) {
        const float across = 0.032f - 0.010f * static_cast<float>(i == 1), up = 1.240f - 0.011f * static_cast<float>(i);
        wear({across, up, -0.159f}, {0.011f, 0.011f, 0.005f}, kShadow);
    }
    wear({-0.011f, 1.213f, -0.159f}, {0.040f, 0.009f, 0.005f}, kShadow);
}

CharacterModel CharacterModel::lolo() {
    CharacterModel model;
    model.head_ = &HeadModel::triangles();
    return model;
}

Mat4 CharacterModel::place(const Lolo& lolo, bool carried) {
    Mat4 place = translation(lolo.body().feet()) * rotation_y(lolo.body().yaw());
    // On the shoulder of the kidnapper, lying forwards.
    if (carried) place = place * translation({0.30f, 1.58f, 0.75f}) * rotation_x(-kQuarterTurn);
    return place * scaling(kLoloScale, kLoloScale, kLoloScale);
}

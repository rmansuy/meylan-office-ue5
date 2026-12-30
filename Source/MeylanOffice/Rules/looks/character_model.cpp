#include "looks/character_model.h"

#include <numbers>

namespace {

constexpr float kQuarterTurn = std::numbers::pi_v<float> / 2;
constexpr float kLoloScale = 0.78f;  // smaller than the others

constexpr Vec3 kSkin{0.90f, 0.72f, 0.58f};
constexpr Vec3 kHoodie{0.09f, 0.10f, 0.12f};
constexpr Vec3 kShadow{0.03f, 0.03f, 0.04f};
constexpr Vec3 kGlow{0.25f, 1.00f, 0.35f};  // of a terminal
constexpr Vec3 kHair{0.44f, 0.31f, 0.22f};
constexpr Vec3 kWhite{0.88f, 0.88f, 0.86f};
constexpr Vec3 kCap{0.05f, 0.08f, 0.16f};
constexpr Vec3 kSteel{0.20f, 0.215f, 0.20f};
constexpr Vec3 kStrap{0.05f, 0.052f, 0.045f};
constexpr Surface kCloth{0.9f, 0};
constexpr Surface kPlate{0.42f, 0.7f};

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

CharacterModel CharacterModel::hacker(HackerKind kind) {
    CharacterModel model;
    model.clothes_ = {0.02f, 0.023f, 0.03f};
    if (kind == HackerKind::Brute) model.dress_brute();
    else if (kind == HackerKind::Boss) model.dress_boss();
    else if (kind == HackerKind::Runner) {
        // In a bright hoodie, with the cap on backwards and headphones.
        model.clothes_ = {0.55f, 0.035f, 0.03f};
        model.add_hood({0.62f, 0.07f, 0.05f}, {0.35f, 0.85f, 1.00f});
        model.add({0, 1.775f, 0.02f}, {0.345f, 0.11f, 0.335f}, kCap, kCloth, 0.055f);
        model.add({0, 1.775f, -0.147f}, {0.09f, 0.045f, 0.012f}, kWhite, kCloth);
        model.add({0, 1.745f, 0.24f}, {0.22f, 0.022f, 0.17f}, kCap, kCloth, 0.010f);
        for (float side : {-1.0f, 1.0f}) model.add({side * 0.185f, 1.64f, 0.01f}, {0.06f, 0.13f, 0.12f}, kShadow, {0.3f, 0.2f}, 0.028f);
    } else model.add_hood(kHoodie, kGlow);
    return model;
}

void CharacterModel::add_hood(Vec3 cloth, Vec3 eyes) {
    for (float side : {-1.0f, 1.0f}) add({side * 0.07f, 1.66f, -0.165f}, {0.08f, 0.04f, 0.02f}, eyes);
    add({0, 1.62f, 0.03f}, {0.34f, 0.40f, 0.32f}, cloth, kCloth, 0.13f);  // hood
    add({0, 1.60f, -0.14f}, {0.23f, 0.26f, 0.06f}, kShadow, {}, 0.025f);
}

// A helmet with a slit, and plates of steel.
void CharacterModel::dress_brute() {
    clothes_ = {0.075f, 0.085f, 0.055f};
    add({0, 1.64f, 0}, {0.36f, 0.42f, 0.38f}, kSteel, kPlate, 0.10f);
    add({0, 1.67f, -0.185f}, {0.28f, 0.055f, 0.03f}, kShadow, {0.1f, 0.2f}, 0.012f);
    add({0, 1.67f, -0.199f}, {0.22f, 0.018f, 0.012f}, {1.00f, 0.38f, 0.04f});
    add({0, 1.53f, -0.17f}, {0.22f, 0.13f, 0.09f}, kSteel, kPlate, 0.04f);
    for (float x : {-0.05f, 0.0f, 0.05f}) add({x, 1.53f, -0.215f}, {0.018f, 0.07f, 0.01f}, kShadow);
    add({0, 1.86f, 0}, {0.05f, 0.05f, 0.32f}, {1.00f, 0.38f, 0.04f}, {0.4f, 0.1f}, 0.02f);

    wear({0, 1.22f, -0.135f}, {0.40f, 0.36f, 0.10f}, kSteel, kPlate, 0.045f);
    wear({0, 1.22f, 0.16f}, {0.42f, 0.40f, 0.10f}, kSteel, kPlate, 0.045f);
    wear({0, 1.25f, -0.188f}, {0.20f, 0.045f, 0.012f}, {1.00f, 0.38f, 0.04f}, {0.4f, 0.1f});
    for (float side : {-1.0f, 1.0f}) {
        wear({side * 0.13f, 1.41f, 0.01f}, {0.09f, 0.045f, 0.32f}, kStrap, kCloth, 0.015f);
        wear({side * 0.215f, 1.12f, 0.01f}, {0.035f, 0.08f, 0.28f}, kStrap, kCloth, 0.012f);
        wear({side * 0.12f, 1.06f, -0.17f}, {0.13f, 0.11f, 0.07f}, kStrap, kCloth, 0.02f);
    }
}

// A white mask that smiles, a crown, and the golden logo of the gang.
void CharacterModel::dress_boss() {
    constexpr Vec3 kPurple{0.16f, 0.045f, 0.24f}, kGold{1.00f, 0.70f, 0.22f}, kRed{1.00f, 0.06f, 0.03f};
    constexpr Surface kShiny{0.22f, 0.9f};
    clothes_ = {0.045f, 0.012f, 0.075f};
    add({0, 1.61f, 0.04f}, {0.36f, 0.42f, 0.32f}, kPurple, kCloth, 0.13f);
    add({0, 1.61f, -0.115f}, {0.25f, 0.33f, 0.11f}, kWhite, {0.25f, 0}, 0.05f);
    for (float side : {-1.0f, 1.0f}) {
        add({side * 0.057f, 1.665f, -0.166f}, {0.075f, 0.032f, 0.016f}, kShadow, {}, 0.007f);
        add({side * 0.057f, 1.662f, -0.174f}, {0.030f, 0.020f, 0.010f}, kRed);
        add({side * 0.057f, 1.705f, -0.167f}, {0.080f, 0.012f, 0.012f}, kShadow);
        add({side * 0.066f, 1.548f, -0.165f}, {0.016f, 0.040f, 0.014f}, kShadow);  // corners of the smile
    }
    add({0, 1.528f, -0.166f}, {0.13f, 0.014f, 0.014f}, kShadow);
    add({0, 1.608f, -0.172f}, {0.030f, 0.070f, 0.025f}, kWhite, {0.25f, 0}, 0.01f);
    // The crown: a ring, with a point at each corner and on each side.
    for (float side : {-1.0f, 1.0f}) {
        add({side * 0.145f, 1.825f, 0.02f}, {0.022f, 0.065f, 0.30f}, kGold, kShiny, 0.008f);
        add({0, 1.825f, 0.02f + side * 0.145f}, {0.30f, 0.065f, 0.022f}, kGold, kShiny, 0.008f);
    }
    for (int x = -1; x <= 1; ++x)
        for (int z = -1; z <= 1; ++z) {
            if (x == 0 && z == 0) continue;
            const Vec3 at{0.145f * static_cast<float>(x), 1.89f, 0.02f + 0.145f * static_cast<float>(z)};
            add(at, {0.034f, 0.10f, 0.034f}, kGold, kShiny, 0.010f);
            add(at + Vec3{0, 0.062f, 0}, {0.040f, 0.040f, 0.040f}, x == 0 || z == 0 ? kRed : kGold, kShiny, 0.018f);
        }

    // On the chest: lapels, a chain and ">_".
    for (float side : {-1.0f, 1.0f}) {
        wear({side * 0.20f, 1.43f, 0.02f}, {0.17f, 0.055f, 0.24f}, kPurple, kCloth, 0.025f);
        wear({side * 0.20f, 1.462f, 0.02f}, {0.14f, 0.014f, 0.20f}, kGold, kShiny, 0.006f);
        for (int i = 0; i < 6; ++i)
            wear({side * (0.115f - 0.018f * static_cast<float>(i)), 1.40f - 0.030f * static_cast<float>(i), -0.125f - 0.004f * static_cast<float>(i)},
                 {0.026f, 0.034f, 0.020f}, kGold, kShiny, 0.009f);
    }
    wear({0, 1.17f, -0.155f}, {0.17f, 0.13f, 0.022f}, kGold, kShiny, 0.010f);
    // Seen from the front, the left is at +x.
    for (int i = 0; i < 3; ++i) {
        const float across = 0.052f - 0.016f * static_cast<float>(i == 1), up = 1.195f - 0.018f * static_cast<float>(i);
        wear({across, up, -0.168f}, {0.018f, 0.018f, 0.008f}, kShadow);
    }
    wear({-0.018f, 1.150f, -0.168f}, {0.065f, 0.014f, 0.008f}, kShadow);
}

CharacterModel CharacterModel::lolo() {
    CharacterModel model;
    model.add({0, 1.76f, 0.025f}, {0.39f, 0.24f, 0.35f}, kHair, {}, 0.10f);
    model.add({0, 1.62f, 0.15f}, {0.39f, 0.32f, 0.08f}, kHair, {}, 0.035f);
    // The whole head: the picture is on its front, and goes around its round edges.
    model.face_ = Box{{-0.18f, 1.35f, -0.17f}, {0.18f, 1.86f, 0.16f}, kSkin}.rounded(0.09f);
    return model;
}

Mat4 CharacterModel::place(const Lolo& lolo, bool carried) {
    Mat4 place = translation(lolo.body().feet()) * rotation_y(lolo.body().yaw());
    // On the shoulder of the kidnapper, lying forwards.
    if (carried) place = place * translation({0.30f, 1.58f, 0.75f}) * rotation_x(-kQuarterTurn);
    return place * scaling(kLoloScale, kLoloScale, kLoloScale);
}

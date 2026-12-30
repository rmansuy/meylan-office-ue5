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
constexpr Surface kCloth{0.9f, 0};

}  // namespace

void CharacterModel::add(Vec3 center, Vec3 size, Vec3 color, Surface surface, float round) {
    const Box box{center - size * 0.5f, center + size * 0.5f, color, false, surface};
    boxes_.push_back(round > 0 ? box.rounded(round) : box);
}

CharacterModel CharacterModel::hacker() {
    CharacterModel model;
    for (float side : {-1.0f, 1.0f}) model.add({side * 0.07f, 1.66f, -0.165f}, {0.08f, 0.04f, 0.02f}, kGlow);  // eyes
    model.add({0, 1.62f, 0.03f}, {0.34f, 0.40f, 0.32f}, kHoodie, kCloth, 0.13f);  // hood
    model.add({0, 1.60f, -0.14f}, {0.23f, 0.26f, 0.06f}, kShadow, {}, 0.025f);
    return model;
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

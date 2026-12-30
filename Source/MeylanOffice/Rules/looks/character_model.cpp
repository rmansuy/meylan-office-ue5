#include "looks/character_model.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

constexpr float kQuarterTurn = std::numbers::pi_v<float> / 2;
constexpr float kFallTime = 0.35f;  // seconds
constexpr float kCrouch = 0.36f;     // metres
constexpr float kLoloScale = 0.78f;  // smaller than the others

constexpr Vec3 kSkin{0.90f, 0.72f, 0.58f};
constexpr Vec3 kHoodie{0.09f, 0.10f, 0.12f};
constexpr Vec3 kBlackTrousers{0.16f, 0.17f, 0.20f};
constexpr Vec3 kGlow{0.25f, 1.00f, 0.35f};  // of a terminal
constexpr Vec3 kWhite{0.95f, 0.95f, 0.95f};
constexpr Vec3 kShirt{0.66f, 0.79f, 0.95f};
constexpr Vec3 kJeans{0.20f, 0.32f, 0.58f};
constexpr Vec3 kHair{0.44f, 0.31f, 0.22f};
constexpr Vec3 kBeard{0.24f, 0.20f, 0.18f};
constexpr Vec3 kEyes{0.05f, 0.05f, 0.05f};
constexpr Surface kCloth{0.9f, 0};
constexpr Vec3 kHurt{1.00f, 0.25f, 0.20f};

float stride(const Character& character) { return 0.16f * std::sin(character.walked() * 4.5f); }

Mat4 placed(const Character& character) { return translation(character.feet()) * rotation_y(character.yaw()); }

}  // namespace

void CharacterModel::add(Vec3 center, Vec3 size, Vec3 color, Surface surface, float round) {
    center.y -= lowered_;
    const Box box{center - size * 0.5f, center + size * 0.5f, color, false, surface};
    boxes_.push_back(round > 0 ? box.rounded(round) : box);
}

void CharacterModel::add_ball(Vec3 center, float size, Vec3 color) {
    add(center, {size, size, size}, color);
    boxes_.back().shape = Shape::Sphere;
}

void CharacterModel::add_legs(float swing, Vec3 trousers, Vec3 shoes) {
    for (float side : {-1.0f, 1.0f}) {
        add({side * 0.11f, 0.44f, side * swing * 0.5f}, {0.17f, 0.72f, 0.19f}, trousers, kCloth, 0.07f);
        add({side * 0.11f, 0.05f, side * swing - 0.04f}, {0.17f, 0.10f, 0.28f}, shoes, {}, 0.045f);
    }
}

CharacterModel CharacterModel::hacker(const Hacker& hacker) {
    CharacterModel model;
    const float swing = stride(hacker.body);
    model.add_legs(swing, kBlackTrousers, kWhite);
    model.add({0, 1.10f, 0}, {0.46f, 0.62f, 0.26f}, kHoodie, kCloth, 0.10f);
    model.add({0, 1.14f, -0.135f}, {0.16f, 0.12f, 0.01f}, kGlow);  // logo
    for (float side : {-1.0f, 1.0f}) {
        // Arms forward, to catch or to hold Lolo.
        model.add({side * 0.29f, 1.28f, -0.22f + side * swing * 0.4f}, {0.12f, 0.13f, 0.52f}, kHoodie, kCloth, 0.055f);
        model.add_ball({side * 0.29f, 1.28f, -0.52f + side * swing * 0.4f}, 0.12f, kSkin);
        model.add({side * 0.07f, 1.66f, -0.165f}, {0.08f, 0.04f, 0.02f}, kGlow);  // eyes
    }
    model.add({0, 1.62f, 0.03f}, {0.34f, 0.40f, 0.32f}, kHoodie, kCloth, 0.13f);  // hood
    model.add({0, 1.60f, -0.14f}, {0.23f, 0.26f, 0.06f}, {0.03f, 0.03f, 0.04f}, {}, 0.025f);
    for (Box& box : model.boxes_) box.color = box.color * (1 - hacker.hurt) + kHurt * hacker.hurt;

    const float fall = std::min(hacker.fallen / kFallTime, 1.0f);
    const float dizzy = 0.35f * std::min(hacker.stunned * 3, 1.0f) * (1 - fall);  // punched
    model.placement_ = placed(hacker.body) * translation({0, 0.15f * fall, 0}) * rotation_x(fall * kQuarterTurn + dizzy);
    return model;
}

CharacterModel CharacterModel::lolo(const Lolo& lolo, bool carried, bool with_picture) {
    CharacterModel model;
    // Carried, Lolo kicks: the kidnapper's steps move the legs.
    const float swing = stride(lolo.body()) * (carried ? 1.5f : 1.0f);
    if (lolo.hidden()) {
        for (float side : {-1.0f, 1.0f}) {  // on the heels
            model.add({side * 0.12f, 0.42f, -0.16f}, {0.18f, 0.20f, 0.46f}, kJeans, kCloth, 0.07f);
            model.add({side * 0.12f, 0.20f, -0.02f}, {0.16f, 0.36f, 0.18f}, kJeans, kCloth, 0.07f);
            model.add({side * 0.12f, 0.05f, -0.06f}, {0.17f, 0.10f, 0.28f}, kWhite, {}, 0.045f);
        }
        model.lowered_ = kCrouch;
    } else {
        model.add_legs(swing, kJeans, kWhite);
    }
    model.add({0, 1.08f, 0}, {0.44f, 0.58f, 0.25f}, kShirt, kCloth, 0.09f);
    model.add({0.11f, 1.12f, -0.13f}, {0.09f, 0.12f, 0.01f}, kWhite);  // badge
    for (float side : {-1.0f, 1.0f}) {
        const float fist = lolo.punches() % 2 == (side > 0) ? lolo.punch() : 0;  // one arm after the other
        if (fist > 0) {
            const float far = 0.30f * std::sin(fist * kQuarterTurn * 2);
            model.add({side * 0.24f, 1.28f, -0.14f - far * 0.5f}, {0.13f, 0.14f, 0.34f}, kShirt, kCloth, 0.05f);
            model.add({side * 0.20f, 1.28f, -0.42f - far}, {0.10f, 0.10f, 0.34f}, kSkin, {}, 0.04f);
            model.add_ball({side * 0.20f, 1.28f, -0.62f - far}, 0.15f, kSkin);
        } else {
            model.add({side * 0.28f, 1.22f, -side * swing * 0.5f}, {0.12f, 0.28f, 0.14f}, kShirt, kCloth, 0.05f);
            model.add({side * 0.28f, 0.95f, -side * swing}, {0.09f, 0.28f, 0.10f}, kSkin, {}, 0.04f);
        }
        if (!with_picture) model.add({side * 0.08f, 1.63f, -0.17f}, {0.05f, 0.04f, 0.02f}, kEyes);
    }
    model.add({0, 1.76f, 0.025f}, {0.39f, 0.24f, 0.35f}, kHair, {}, 0.10f);
    model.add({0, 1.62f, 0.15f}, {0.39f, 0.32f, 0.08f}, kHair, {}, 0.035f);
    if (with_picture) {
        // The whole head: the picture is on its front, and goes around its round edges.
        const Vec3 down{0, -model.lowered_, 0};
        model.face_ = Box{Vec3{-0.18f, 1.35f, -0.17f} + down, Vec3{0.18f, 1.86f, 0.16f} + down, kSkin}.rounded(0.09f);
    } else {
        model.add({0, 1.60f, 0}, {0.36f, 0.50f, 0.32f}, kSkin, {}, 0.09f);
        model.add({0, 1.42f, -0.14f}, {0.24f, 0.16f, 0.07f}, kBeard, {}, 0.03f);
    }

    model.placement_ = placed(lolo.body());
    // On the shoulder of the kidnapper, lying forwards.
    if (carried) model.placement_ = model.placement_ * translation({0.30f, 1.58f, 0.75f}) * rotation_x(-kQuarterTurn);
    model.placement_ = model.placement_ * scaling(kLoloScale, kLoloScale, kLoloScale);
    return model;
}

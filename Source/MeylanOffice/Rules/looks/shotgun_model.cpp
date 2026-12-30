#include "looks/shotgun_model.h"

namespace {

struct Paint {
    Vec3 color;
    Surface surface;
};

constexpr Paint kSteel{{0.20f, 0.21f, 0.23f}, {0.38f, 0.85f}};
constexpr Paint kBlack{{0.10f, 0.10f, 0.11f}, {0.55f, 0.4f}};
constexpr Paint kWood{{0.29f, 0.19f, 0.13f}, {0.45f, 0, Relief::Wood}};
constexpr Paint kRubber{{0.05f, 0.05f, 0.05f}, {0.9f, 0}};
constexpr Paint kBrass{{0.85f, 0.60f, 0.22f}, {0.3f, 0.9f}};

constexpr float kBarrel = 0.078f, kTube = 0.044f;  // heights
constexpr float kEnd = -0.71f;
constexpr float kPumpWay = 0.085f;

Box block(Vec3 center, Vec3 size, const Paint& paint, float round = 0) {
    const Box box{center - size * 0.5f, center + size * 0.5f, paint.color, false, paint.surface};
    return round > 0 ? box.rounded(round) : box;
}

Box tube(float height, float from, float to, float wide, const Paint& paint) {
    Box box = block({0, height, (from + to) / 2}, {wide, wide, from - to}, paint);
    box.shape = Shape::Cylinder;
    return box;
}

}  // namespace

ShotgunModel::ShotgunModel(float pump_back) {
    parts_.push_back({translation({0, 0, 0}),
                      {
                          tube(kBarrel, -0.20f, kEnd, 0.027f, kSteel),
                          tube(kTube, -0.20f, -0.63f, 0.028f, kSteel),
                          tube(kTube, -0.63f, -0.655f, 0.032f, kBlack),
                          block({0, 0.061f, -0.60f}, {0.034f, 0.064f, 0.016f}, kBlack, 0.006f),   // holds the two tubes
                          block({0, kBarrel + 0.017f, kEnd + 0.015f}, {0.005f, 0.008f, 0.008f}, kBrass),  // sight
                          block({0, 0.057f, -0.10f}, {0.037f, 0.070f, 0.24f}, kSteel, 0.012f),    // where the shells go in
                          block({0.0188f, 0.064f, -0.12f}, {0.002f, 0.022f, 0.075f}, kBlack),
                          block({0, -0.018f, -0.075f}, {0.012f, 0.005f, 0.075f}, kBlack),         // trigger guard
                          block({0, 0.002f, -0.112f}, {0.012f, 0.042f, 0.005f}, kBlack),
                          block({0, 0.006f, -0.070f}, {0.007f, 0.028f, 0.008f}, kBrass),
                      }});
    parts_.push_back({rotation_x(-0.32f), {block({0, -0.030f, 0.018f}, {0.036f, 0.125f, 0.050f}, kWood, 0.016f)}});  // grip
    parts_.push_back({translation({0, 0.036f, 0.02f}) * rotation_x(0.10f),
                      {
                          block({0, 0, 0.08f}, {0.036f, 0.056f, 0.16f}, kWood, 0.016f),  // stock
                          block({0, -0.018f, 0.24f}, {0.042f, 0.105f, 0.22f}, kWood, 0.018f),
                          block({0, -0.018f, 0.356f}, {0.043f, 0.110f, 0.018f}, kRubber, 0.008f),
                      }});
    Part pump{translation({0, 0, kPumpWay * pump_back}), {block({0, kTube - 0.002f, -0.33f}, {0.052f, 0.050f, 0.17f}, kWood, 0.020f)}};
    for (int i = 0; i < 5; ++i)
        pump.boxes.push_back(block({0, kTube - 0.002f, -0.27f - 0.03f * static_cast<float>(i)}, {0.054f, 0.052f, 0.006f}, kBlack, 0.020f));
    parts_.push_back(pump);
}

Vec3 ShotgunModel::muzzle() { return {0, kBarrel, kEnd}; }

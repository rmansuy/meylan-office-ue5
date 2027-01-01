#include "game/building.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {

constexpr float kStorey = 2.8f;    // about this high
constexpr float kPlinth = 0.35f;
constexpr float kParapet = 0.60f;  // around the roof
constexpr float kWall = 0.35f;     // thickness
constexpr float kPane = -0.24f;    // the glass, behind the face of the wall
constexpr float kBay = 2.9f;       // from one window to the next, about

}  // namespace

const Building::Paint Building::kFrame{{0.82f, 0.83f, 0.84f}, {0.4f, 0.2f}};
const Building::Paint Building::kDark{{0.09f, 0.095f, 0.105f}, {0.45f, 0.3f}};
const Building::Paint Building::kMetal{{0.52f, 0.54f, 0.57f}, {0.4f, 0.7f}};
const Building::Paint Building::kStone{{0.60f, 0.59f, 0.56f}, {0.85f, 0, Relief::Concrete}};
const Building::Paint Building::kWhite{{0.84f, 0.84f, 0.81f}, {0.8f, 0, Relief::Plaster}};
const Building::Paint Building::kWood{{0.46f, 0.29f, 0.16f}, {0.65f, 0, Relief::Wood}};
const Building::Paint Building::kGravel{{0.42f, 0.41f, 0.39f}, {0.95f, 0, Relief::Concrete}};
const Building::Paint Building::kLight{{0.95f, 0.93f, 0.86f}, {0.4f, 0, Relief::None, Glow::Led}};

Building::Style Building::style(const std::string& name) {
    if (name == "brick") return Style::Brick;
    if (name == "ribbon") return Style::Ribbon;
    if (name == "fins") return Style::Fins;
    throw std::runtime_error("no building style \"" + name + "\": it is brick, ribbon or fins");
}

Building::Building(Vec3 base, Vec3 size, int front, Vec3 color, Style style)
    : base_(base), size_(size), style_(style), wall_{color, {0.88f, 0, style == Style::Fins ? Relief::Plaster : Relief::Concrete}},
      floors_(std::max(1, static_cast<int>(std::lround((size.y - kPlinth - kParapet) / kStorey)))),
      storey_((size.y - kPlinth - kParapet) / static_cast<float>(floors_)), roof_(size.y - kParapet),
      dice_(static_cast<unsigned>(std::lround(std::abs(base.x * 31 + base.z * 17)))) {
    const Vec3 half = size * 0.5f;
    // All that is dark behind the windows, and a path around.
    add_box({0, roof_ / 2, 0}, {size.x - 2 * kWall, roof_ - 0.1f, size.z - 2 * kWall}, kDark);
    add_box({0, 0.04f, 0}, {size.x + 2.4f, 0.08f, size.z + 2.4f}, kStone);
    // The sides to the north and the south go from corner to corner, the two others between them.
    const Side sides[] = {
        {base + Vec3{half.x, 0, 0}, {0, 0, -1}, {1, 0, 0}, half.z - kWall, front == 0},
        {base + Vec3{0, 0, -half.z}, {-1, 0, 0}, {0, 0, -1}, half.x, front == 1},
        {base + Vec3{-half.x, 0, 0}, {0, 0, 1}, {-1, 0, 0}, half.z - kWall, front == 2},
        {base + Vec3{0, 0, half.z}, {1, 0, 0}, {0, 0, 1}, half.x, front == 3},
    };
    for (const Side& side : sides) add_side(side);
    add_roof();
}

float Building::random(float from, float to) {
    return from + (to - from) * static_cast<float>(dice_() % 10007) / 10007;  // the same with every compiler
}

void Building::add(const Side& side, Span along, Span up, Span out, const Paint& paint) {
    const Vec3 a = side.middle + side.right * along.from + side.out * out.from + Vec3{0, up.from, 0};
    const Vec3 b = side.middle + side.right * along.to + side.out * out.to + Vec3{0, up.to, 0};
    Box box{{std::min(a.x, b.x), a.y, std::min(a.z, b.z)}, {std::max(a.x, b.x), b.y, std::max(a.z, b.z)}, paint.color};
    box.surface = paint.surface;
    blocks_.push_back(box);
}

void Building::add_box(Vec3 center, Vec3 size, const Paint& paint) {
    Box box{base_ + center - size * 0.5f, base_ + center + size * 0.5f, paint.color};
    box.surface = paint.surface;
    blocks_.push_back(box);
}

void Building::add_side(const Side& side) {
    const float length = 2 * side.half;
    int bays = std::max(1, static_cast<int>(std::lround(length / kBay)));
    if (bays % 2 == 0) --bays;  // one of them in the middle, for the entrance
    const float bay = length / static_cast<float>(bays);
    const int door = side.front ? bays / 2 : -1;
    const auto edge = [&](int i) { return -side.half + bay * static_cast<float>(i); };
    const Span whole{-side.half, side.half}, deep{-kWall, 0};

    // The plinth, open for the entrance.
    if (door < 0) add(side, whole, {0, kPlinth}, {-kWall, 0.03f}, kStone);
    else {
        add(side, {whole.from, edge(door)}, {0, kPlinth}, {-kWall, 0.03f}, kStone);
        add(side, {edge(door + 1), whole.to}, {0, kPlinth}, {-kWall, 0.03f}, kStone);
    }

    // How a window sits in its bay.
    const float margin = style_ == Style::Brick ? 0.27f * bay : style_ == Style::Ribbon ? 0.03f : 0.09f;
    const float sill = style_ == Style::Brick ? 0.85f : style_ == Style::Ribbon ? 0.95f : 0.12f;
    const float head = storey_ - (style_ == Style::Brick ? 0.42f : style_ == Style::Ribbon ? 0.35f : 0.22f);
    const Paint& frame = style_ == Style::Brick ? kFrame : kDark;

    for (int floor = 0; floor < floors_; ++floor) {
        const float foot = kPlinth + storey_ * static_cast<float>(floor);
        const bool cut = floor == 0 && door >= 0;
        // Bands of wall under and above the windows.
        for (const Span& part : cut ? std::vector<Span>{{whole.from, edge(door)}, {edge(door + 1), whole.to}} : std::vector<Span>{whole}) {
            add(side, part, {foot, foot + sill}, deep, wall_);
            if (style_ == Style::Ribbon) add(side, part, {foot + sill, foot + sill + 0.05f}, {-kWall, 0.05f}, kMetal);
        }
        add(side, whole, {foot + head, foot + storey_}, deep, wall_);
        if (style_ == Style::Ribbon) add(side, whole, {foot + head - 0.03f, foot + head + 0.03f}, {0, 0.55f}, kMetal);  // for the shade
        if (style_ == Style::Fins) add(side, whole, {foot + storey_ - 0.12f, foot + storey_ + 0.06f}, {-kWall, 0.12f}, kWhite);

        for (int i = 0; i < bays; ++i) {
            const Span window{edge(i) + margin, edge(i + 1) - margin};
            if (style_ == Style::Brick)
                for (const Span& pier : {Span{edge(i), window.from}, Span{window.to, edge(i + 1)}})
                    if (!(cut && i == door)) add(side, pier, {foot + sill, foot + head}, deep, wall_);
            if (cut && i == door) {
                add_entrance(side, {edge(i), edge(i + 1)});
                continue;
            }
            if (style_ == Style::Fins && random(0, 1) < 0.16f) {  // a part of the wall in place of a window
                add(side, window, {foot + sill, foot + head}, {-kWall, -0.08f}, kWood);
                continue;
            }
            add_window(side, window, {foot + sill, foot + head}, style_ == Style::Brick ? 2 : 3, frame);
            if (style_ == Style::Brick) {
                add(side, {window.from - 0.08f, window.to + 0.08f}, {foot + sill - 0.08f, foot + sill}, {-0.2f, 0.07f}, kStone);
                add(side, {window.from - 0.14f, window.to + 0.14f}, {foot + head, foot + head + 0.20f}, {-0.2f, 0.025f}, kStone);
            }
            if (style_ == Style::Fins && floor > 0 && i % 3 == 1) add_balcony(side, {edge(i), edge(i + 1)}, foot);
        }
    }
    if (style_ == Style::Ribbon)  // the corners
        for (const Span& corner : {Span{whole.from, whole.from + 0.5f}, Span{whole.to - 0.5f, whole.to}})
            add(side, corner, {kPlinth, roof_}, {-kWall, 0.02f}, wall_);
    if (style_ == Style::Fins)
        for (int i = 0; i <= bays; ++i) {
            const float at = std::clamp(edge(i), whole.from + 0.06f, whole.to - 0.06f);
            add(side, {at - 0.05f, at + 0.05f}, {i == door || i == door + 1 ? (door >= 0 ? kPlinth + storey_ : kPlinth) : kPlinth, roof_}, {-0.2f, 0.24f}, kWhite);
        }
    // The top of the wall, and a pipe for the rain.
    add(side, whole, {roof_, roof_ + kParapet - 0.06f}, {-0.28f, 0}, wall_);
    add(side, whole, {roof_ + kParapet - 0.06f, roof_ + kParapet}, {-0.33f, 0.05f}, kMetal);
    if (!side.front && style_ != Style::Fins) add(side, {side.half - 0.34f, side.half - 0.24f}, {0.1f, roof_ + 0.1f}, {0.03f, 0.13f}, kMetal);
}

void Building::add_window(const Side& side, Span along, Span up, int panes, const Paint& frame) {
    // Not two of them reflect the same.
    const float tone = random(0.7f, 1.5f);
    const Paint glass{Vec3{0.055f, 0.075f, 0.090f} * tone, {random(0.05f, 0.11f), 0.35f}};
    add(side, along, up, {kPane - 0.02f, kPane}, glass);
    // Somebody is still there behind some of them. Not with random(): it would change all the building.
    const Box& pane = blocks_.back();
    const float who = std::abs(std::sin(pane.min.x * 12.99f + pane.min.y * 78.23f + pane.min.z * 37.72f)) * 100, there = who - std::floor(who);
    if (there < 0.30f) {
        Box lit = pane;
        for (int axis = 0; axis < 3; ++axis) {
            lit.min[axis] += 0.004f * side.out[axis];
            lit.max[axis] += 0.004f * side.out[axis];
        }
        lit.color = there < 0.06f ? Vec3{0.40f, 0.55f, 0.80f} : Vec3{1.0f, 0.66f, 0.30f} * (0.5f + 2 * there);
        lit.surface = {0.5f, 0, Relief::None, Glow::Lamp};
        lit_.push_back(lit);
    }
    if (random(0, 1) < 0.45f) {  // a blind, more or less down
        const float down = (up.to - up.from) * random(0.15f, 0.85f);
        const float grey = random(0.62f, 0.82f);
        add(side, {along.from + 0.05f, along.to - 0.05f}, {up.to - down, up.to}, {kPane, kPane + 0.02f}, {{grey, grey * 0.98f, grey * 0.93f}, {0.9f, 0}});
    }
    constexpr float kThin = 0.05f;
    const Span out{kPane, kPane + 0.07f};
    add(side, along, {up.from, up.from + kThin}, out, frame);
    add(side, along, {up.to - kThin, up.to}, out, frame);
    for (int i = 0; i <= panes; ++i) {
        const float at = along.from + (along.to - along.from - kThin) * static_cast<float>(i) / static_cast<float>(panes);
        add(side, {at, at + kThin}, up, out, frame);
    }
}

void Building::add_entrance(const Side& side, Span along) {
    const float top = kPlinth + storey_, high = 2.45f, middle = (along.from + along.to) / 2;
    const Paint glass{{0.07f, 0.09f, 0.10f}, {0.06f, 0.35f}};
    for (const Span& jamb : {Span{along.from, along.from + 0.25f}, Span{along.to - 0.25f, along.to}}) add(side, jamb, {0, top - 0.1f}, {-kWall, 0.02f}, kDark);
    const Span door{along.from + 0.25f, along.to - 0.25f};
    add(side, door, {0.08f, high}, {-0.30f, -0.28f}, glass);
    add(side, door, {high, top - 0.1f}, {-kWall, -0.10f}, kDark);
    for (float at : {door.from + 0.03f, middle, door.to - 0.03f}) add(side, {at - 0.03f, at + 0.03f}, {0.08f, high}, {-0.28f, -0.22f}, kMetal);
    for (float at : {-0.12f, 0.12f}) add(side, {middle + at - 0.015f, middle + at + 0.015f}, {0.85f, 1.65f}, {-0.24f, -0.19f}, kMetal);
    // A roof in front of it with its lamp, a mat and two steps.
    add(side, {along.from - 0.4f, along.to + 0.4f}, {high + 0.12f, high + 0.30f}, {0, 1.9f}, kDark);
    add(side, {along.from - 0.42f, along.to + 0.42f}, {high + 0.28f, high + 0.33f}, {0, 1.92f}, kMetal);
    add(side, {middle - 0.6f, middle + 0.6f}, {high + 0.10f, high + 0.12f}, {0.8f, 0.95f}, kLight);
    for (float at : {along.from - 0.25f, along.to + 0.25f}) add(side, {at - 0.05f, at + 0.05f}, {0.08f, high + 0.12f}, {1.68f, 1.78f}, kMetal);
    add(side, {along.from - 0.4f, along.to + 0.4f}, {0.08f, 0.12f}, {0, 2.0f}, kStone);
    add(side, {middle - 0.8f, middle + 0.8f}, {0.12f, 0.135f}, {0.1f, 0.9f}, kDark);
}

void Building::add_balcony(const Side& side, Span along, float up) {
    constexpr float kDeep = 1.25f, kHigh = 1.0f;
    const Span inner{along.from + 0.05f, along.to - 0.05f};
    add(side, inner, {up - 0.12f, up + 0.06f}, {0.1f, kDeep}, kWhite);
    add(side, inner, {up + kHigh, up + kHigh + 0.05f}, {kDeep - 0.06f, kDeep}, kDark);
    const int bars = static_cast<int>((inner.to - inner.from) / 0.13f);
    for (int i = 0; i <= bars; ++i) {
        const float at = inner.from + 0.01f + (inner.to - inner.from - 0.02f) * static_cast<float>(i) / static_cast<float>(bars);
        add(side, {at - 0.01f, at + 0.01f}, {up + 0.06f, up + kHigh}, {kDeep - 0.04f, kDeep - 0.02f}, kDark);
    }
    for (float at : {inner.from, inner.to - 0.03f}) add(side, {at, at + 0.03f}, {up + 0.06f, up + kHigh + 0.02f}, {0.24f, kDeep - 0.03f}, kWhite);
}

void Building::add_roof() {
    add_box({0, roof_ - 0.02f, 0}, {size_.x - 0.5f, 0.12f, size_.z - 0.5f}, kGravel);
    const bool wide = size_.x > size_.z;
    const float length = std::max(size_.x, size_.z), depth = std::min(size_.x, size_.z), top = roof_ + 0.04f;
    // along the long side, across, and up from the roof
    const auto put = [&](float along, float across, float up, Vec3 size, const Paint& paint) {
        const float y = top + up + size.y / 2;
        add_box(wide ? Vec3{along, y, across} : Vec3{across, y, along}, wide ? size : Vec3{size.z, size.y, size.x}, paint);
    };
    // The way up from the stairs, with the machine of the elevator.
    const float stairs = length * random(-0.32f, -0.22f);
    put(stairs, 0, 0, {4.6f, 2.3f, 3.2f}, wall_);
    put(stairs, 0, 2.3f, {4.9f, 0.10f, 3.5f}, kMetal);
    put(stairs + 2.31f, 0.4f, 0.05f, {0.05f, 2.0f, 0.95f}, kDark);
    put(stairs - 0.8f, -1.62f, 1.2f, {1.2f, 0.6f, 0.04f}, kDark);
    // Machines for the air: a box with its grids and its fan, on feet, and their pipe.
    const int machines = 2 + static_cast<int>(random(0, 2.9f));
    const float start = length * 0.02f, across = depth * random(-0.18f, 0.12f);
    for (int i = 0; i < machines; ++i) {
        const float at = start + 2.7f * static_cast<float>(i);
        if (at + 1.2f > length / 2 - 1) break;
        put(at, across, 0.15f, {1.9f, 1.15f, 1.1f}, kFrame);
        for (float side : {-1.0f, 1.0f}) put(at, across + side * 0.56f, 0.30f, {1.6f, 0.80f, 0.03f}, kDark);
        put(at, across, 1.30f, {0.85f, 0.08f, 0.85f}, kDark);
        for (float foot : {-0.75f, 0.75f}) put(at + foot, across, 0, {0.12f, 0.15f, 1.2f}, kMetal);
    }
    put((stairs + start) / 2 + 1.0f, across, 0.25f, {std::max(1.0f, start - stairs - 3.0f), 0.30f, 0.35f}, kMetal);
    // Solar panels on some, chimneys for the air on the others.
    if (style_ != Style::Brick) {
        for (float row = depth * 0.24f; row < depth / 2 - 1.0f; row += 1.6f)
            for (float at = start; at < length / 2 - 1.6f; at += 1.75f) {
                put(at, row, 0.28f, {1.65f, 0.04f, 1.0f}, {{0.03f, 0.05f, 0.12f}, {0.12f, 0.3f}});
                put(at, row, 0, {0.06f, 0.28f, 0.9f}, kMetal);
            }
    }
    for (int i = 0; i < 4; ++i) {
        const float at = length * random(-0.1f, 0.44f), row = depth * random(-0.40f, -0.30f);
        put(at, row, 0, {0.35f, 0.7f, 0.35f}, kStone);
        put(at, row, 0.75f, {0.45f, 0.05f, 0.45f}, kMetal);
    }
    put(stairs, 1.2f, 2.4f, {0.05f, 2.2f, 0.05f}, kMetal);  // antenna
    put(stairs, 1.2f, 4.0f, {0.9f, 0.03f, 0.03f}, kMetal);
}

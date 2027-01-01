#include "game/hit.h"

#include <cmath>
#include <limits>

namespace {

HitKind kind_of(const Box& box) {
    if (box.glass) return HitKind::Glass;
    if (box.surface.relief == Relief::Wood) return HitKind::Wood;
    if (box.surface.relief == Relief::Grass) return HitKind::Earth;
    const bool electric = box.surface.glow != Glow::None;
    return electric || box.surface.metallic > 0.25f || box.surface.relief == Relief::Metal ? HitKind::Metal : HitKind::Dust;
}

}  // namespace

Hit Hit::on(const Box& box, Vec3 place, Vec3 direction) {
    Hit hit{place, direction * -1.0f, direction, kind_of(box), box.color};
    float nearest = std::numeric_limits<float>::infinity();
    for (int axis = 0; axis < 3; ++axis)
        for (float side : {-1.0f, 1.0f}) {
            const float away = std::abs(place[axis] - (side < 0 ? box.min : box.max)[axis]);
            if (away >= nearest || direction[axis] * side > 0) continue;  // a bullet does not come from inside
            nearest = away;
            hit.out = {};
            hit.out[axis] = side;
        }
    if (box.glass) hit.pane = box;
    return hit;
}

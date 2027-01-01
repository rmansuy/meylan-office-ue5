#include "looks/sculpture.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

using Point = Sculpture::Point;

constexpr float kSoft = 0.80f;  // two faces closer than this angle (its cosine) look like one curve

float turning(Point a, Point b, Point c) { return (b.along - a.along) * (c.up - a.up) - (b.up - a.up) * (c.along - a.along); }

Point unit(Point p) {
    const float length = std::hypot(p.along, p.up);
    return length > 0 ? Point{p.along / length, p.up / length} : p;
}

bool inside(Point p, Point a, Point b, Point c) { return turning(a, b, p) >= 0 && turning(b, c, p) >= 0 && turning(c, a, p) >= 0; }

// Cut into triangles, one ear after the other. The outline goes counterclockwise.
std::vector<std::size_t> ears(const std::vector<Point>& outline) {
    std::vector<std::size_t> left(outline.size()), found;
    for (std::size_t i = 0; i < left.size(); ++i) left[i] = i;
    while (left.size() > 2) {
        std::size_t best = left.size();
        for (std::size_t i = 0; i < left.size() && best == left.size(); ++i) {
            const std::size_t a = left[(i + left.size() - 1) % left.size()], b = left[i], c = left[(i + 1) % left.size()];
            if (turning(outline[a], outline[b], outline[c]) <= 0) continue;
            const bool free = std::none_of(left.begin(), left.end(), [&](std::size_t p) {
                return p != a && p != b && p != c && inside(outline[p], outline[a], outline[b], outline[c]);
            });
            if (free) best = i;
        }
        if (best == left.size()) best = 0;  // only flat ones are left
        for (std::size_t step : {left.size() - 1, std::size_t{0}, std::size_t{1}}) found.push_back(left[(best + step) % left.size()]);
        left.erase(left.begin() + static_cast<std::ptrdiff_t>(best));
    }
    return found;
}

}  // namespace

void Sculpture::triangle(const ModelVertex& a, const ModelVertex& b, const ModelVertex& c) {
    const Vec3 way = cross(b.position - a.position, c.position - a.position);
    const bool good = dot(way, a.normal + b.normal + c.normal) >= 0;
    triangles_.insert(triangles_.end(), {a, good ? b : c, good ? c : b});
}

void Sculpture::strip(const ModelVertex& a, const ModelVertex& b, const ModelVertex& c, const ModelVertex& d) {
    triangle(a, b, c);
    triangle(a, c, d);
}

void Sculpture::extrude(const std::vector<Point>& given, float width, float narrower, float bevel, const Paint& paint) {
    std::vector<Point> outline = given;
    float area = 0;
    for (std::size_t i = 0; i < outline.size(); ++i) {
        const Point a = outline[i], b = outline[(i + 1) % outline.size()];
        area += a.along * b.up - b.along * a.up;
    }
    if (area < 0) std::reverse(outline.begin(), outline.end());
    const std::size_t count = outline.size();
    const float bottom = std::min_element(outline.begin(), outline.end(), [](Point a, Point b) { return a.up < b.up; })->up;

    // The way out of each edge, and the outline a little smaller.
    std::vector<Point> out(count), inner(count);
    for (std::size_t i = 0; i < count; ++i) {
        const Point a = outline[i], b = outline[(i + 1) % count];
        out[i] = unit({b.up - a.up, a.along - b.along});
    }
    for (std::size_t i = 0; i < count; ++i) {
        const Point p = out[(i + count - 1) % count], n = out[i], middle = unit({p.along + n.along, p.up + n.up});
        const float far = bevel / std::max(0.5f, middle.along * n.along + middle.up * n.up);
        inner[i] = {outline[i].along - middle.along * far, outline[i].up - middle.up * far};
    }
    const auto half = [&](float up) { return width - narrower * (up - bottom); };
    const auto normal = [&](std::size_t edge, std::size_t corner) {
        const std::size_t other = corner == edge ? (edge + count - 1) % count : (edge + 1) % count;
        const Point a = out[edge], b = out[other];
        const Point n = a.along * b.along + a.up * b.up > kSoft ? unit({a.along + b.along, a.up + b.up}) : a;
        return Vec3{0, n.up, n.along};
    };

    const std::vector<std::size_t> flat = ears(inner);
    for (float side : {-1.0f, 1.0f}) {
        const Vec3 aside = normalize({side, narrower, 0});
        const auto cap = [&](std::size_t i) {
            return ModelVertex{{side * half(inner[i].up), inner[i].up, inner[i].along}, aside, paint.color, paint.surface};
        };
        for (std::size_t i = 0; i + 2 < flat.size(); i += 3) triangle(cap(flat[i]), cap(flat[i + 1]), cap(flat[i + 2]));
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t j = (i + 1) % count;
            const auto wall = [&](std::size_t corner, float x) {
                return ModelVertex{{x, outline[corner].up, outline[corner].along}, normal(i, corner), paint.color, paint.surface};
            };
            const float at_i = side * (half(outline[i].up) - bevel), at_j = side * (half(outline[j].up) - bevel);
            strip(wall(i, at_i), wall(j, at_j), cap(j), cap(i));
            strip(wall(i, 0), wall(j, 0), wall(j, at_j), wall(i, at_i));
        }
    }
}

void Sculpture::turn(const std::vector<Point>& profile, Vec3 middle, const Paint& paint, int sides) {
    const auto at = [&](std::size_t point, Point normal, int side) {
        const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(side) / static_cast<float>(sides);
        const float c = std::cos(angle), s = std::sin(angle);
        const Point p = profile[point];
        return ModelVertex{middle + Vec3{p.along, p.up * c, p.up * s}, {normal.along, normal.up * c, normal.up * s}, paint.color, paint.surface};
    };
    const auto out = [&](std::size_t edge) {
        const Point a = profile[edge], b = profile[edge + 1];
        return unit({a.up - b.up, b.along - a.along});
    };
    const auto soft = [&](std::size_t edge, std::size_t other) {
        const Point a = out(edge), b = out(other);
        return a.along * b.along + a.up * b.up > kSoft ? unit({a.along + b.along, a.up + b.up}) : a;
    };
    for (std::size_t i = 0; i + 1 < profile.size(); ++i) {
        const Point first = i > 0 ? soft(i, i - 1) : out(i), last = i + 2 < profile.size() ? soft(i, i + 1) : out(i);
        for (int side = 0; side < sides; ++side) strip(at(i, first, side), at(i + 1, last, side), at(i + 1, last, side + 1), at(i, first, side + 1));
    }
}

void Sculpture::cover(const Hull& hull, float from, float to, float low, float high, float above, const Paint& paint) {
    const int length = std::max(2, static_cast<int>(std::ceil((to - from) / 0.07f)));
    const int around = std::max(2, static_cast<int>(std::ceil((high - low) / 0.13f)));
    const auto at = [&](int i, int k) {
        const float along = std::lerp(from, to, static_cast<float>(i) / static_cast<float>(length));
        const float angle = std::lerp(low, high, static_cast<float>(k) / static_cast<float>(around));
        const Vec3 out = hull.out(along, angle);
        return ModelVertex{hull.skin(along, angle) + out * above, out, paint.color, paint.surface};
    };
    for (int i = 0; i < length; ++i)
        for (int k = 0; k < around; ++k) strip(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1));
}

void Sculpture::pipe(const std::vector<Vec3>& path, float radius, const Paint& paint) {
    constexpr int kSides = 14;
    const std::size_t count = path.size();
    const auto way = [&](std::size_t i) { return normalize(path[std::min(i + 1, count - 1)] - path[i > 0 ? i - 1 : 0]); };
    // Two directions across the tube, kept from one point to the next so that it does not twist.
    std::vector<Vec3> first(count), second(count);
    Vec3 across = std::abs(way(0).y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    for (std::size_t i = 0; i < count; ++i) {
        second[i] = normalize(cross(way(i), across));
        first[i] = across = cross(second[i], way(i));
    }
    const auto at = [&](std::size_t i, int side) {
        const float angle = 2 * std::numbers::pi_v<float> * static_cast<float>(side) / kSides;
        const Vec3 out = first[i] * std::cos(angle) + second[i] * std::sin(angle);
        return ModelVertex{path[i] + out * radius, out, paint.color, paint.surface};
    };
    for (std::size_t i = 0; i + 1 < count; ++i)
        for (int side = 0; side < kSides; ++side) strip(at(i, side), at(i + 1, side), at(i + 1, side + 1), at(i, side + 1));
    for (std::size_t end : {std::size_t{0}, count - 1}) {
        std::vector<Vec3> edge;
        for (int side = 0; side < kSides; ++side) edge.push_back(at(end, side).position);
        plate(edge, way(end) * (end == 0 ? -1.0f : 1.0f), paint);
    }
}

void Sculpture::plate(const std::vector<Vec3>& corners, Vec3 from, const Paint& paint) {
    Vec3 normal = normalize(cross(corners[1] - corners[0], corners[2] - corners[0]));
    if (dot(normal, from) < 0) normal = normal * -1.0f;
    const auto corner = [&](std::size_t i) { return ModelVertex{corners[i], normal, paint.color, paint.surface}; };
    for (std::size_t i = 1; i + 1 < corners.size(); ++i) triangle(corner(0), corner(i), corner(i + 1));
}

std::vector<Sculpture::Point> Sculpture::rounded(std::vector<Point> outline, std::size_t corner, float radius) {
    constexpr int kSteps = 6;
    const std::size_t count = outline.size();
    const Point here = outline[corner], before = outline[(corner + count - 1) % count], after = outline[(corner + 1) % count];
    const auto towards = [&](Point there) {
        const Point way = unit({there.along - here.along, there.up - here.up});
        const float far = std::min(radius, 0.48f * std::hypot(there.along - here.along, there.up - here.up));
        return Point{here.along + way.along * far, here.up + way.up * far};
    };
    const Point a = towards(before), b = towards(after);
    std::vector<Point> curve;
    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps, u = 1 - t;
        curve.push_back({u * u * a.along + 2 * u * t * here.along + t * t * b.along, u * u * a.up + 2 * u * t * here.up + t * t * b.up});
    }
    const auto place = outline.erase(outline.begin() + static_cast<std::ptrdiff_t>(corner));
    outline.insert(place, curve.begin(), curve.end());
    return outline;
}

std::vector<Sculpture::Point> Sculpture::arch(Point middle, float radius, bool backwards) {
    constexpr int kSteps = 16;
    std::vector<Point> curve;
    for (int i = 0; i <= kSteps; ++i) {
        const float angle = std::numbers::pi_v<float> * static_cast<float>(i) / kSteps;
        curve.push_back({middle.along + (backwards ? 1.0f : -1.0f) * radius * std::cos(angle), middle.up + radius * std::sin(angle)});
    }
    return curve;
}

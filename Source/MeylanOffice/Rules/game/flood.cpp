#include "game/flood.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <utility>

namespace {

constexpr float kSquare = 0.1f;      // metres
constexpr float kFirst = 1.0f;       // the water is already there when the game begins
constexpr float kFarthest = 6.0f;
constexpr float kSlower = 100.0f;    // seconds
constexpr float kWall = 1.9f;        // metres: lower things have feet, and the water goes under
constexpr float kSole = 0.05f;       // how far above the floor feet are still in the water
constexpr float kSameFloor = 0.03f;

bool covers(const Box& box, float x, float z) { return x >= box.min.x && x <= box.max.x && z >= box.min.z && z <= box.max.z; }

}  // namespace

Vec3 Flood::Source::bowl() const {
    const float ahead = size.x * 0.13f;
    return base + Vec3{std::cos(yaw) * ahead, size.y * 0.55f, -std::sin(yaw) * ahead};
}

float Flood::reach(float elapsed) { return kFirst + (kFarthest - kFirst) * (1 - std::exp(-std::max(0.0f, elapsed) / kSlower)); }

Flood::Flood(const Level& level) {
    std::vector<float> heights;
    for (const ModelPlace& place : level.furniture) {
        if (place.name != "toilet") continue;
        sources_.push_back({place.base, place.size, place.yaw});
        if (std::none_of(heights.begin(), heights.end(), [&](float height) { return std::abs(height - place.base.y) < kSameFloor; })) heights.push_back(place.base.y);
    }
    for (const float height : heights) spread(level, height);
}

float Flood::Storey::way(int column, int row) const {
    if (column < 0 || row < 0 || column >= columns || row >= rows) return -1;
    return ways[static_cast<std::size_t>(row) * columns + column];
}

// The shortest way from the closest toilet to each corner, square after square.
void Flood::spread(const Level& level, float height) {
    std::vector<Source> here;
    Box around{{1e9f, height, 1e9f}, {-1e9f, height, -1e9f}, {}};
    for (const Source& source : sources_) {
        if (std::abs(source.base.y - height) >= kSameFloor) continue;
        here.push_back(source);
        for (const int axis : {0, 2}) {
            around.min[axis] = std::min(around.min[axis], source.base[axis] - kFarthest);
            around.max[axis] = std::max(around.max[axis], source.base[axis] + kFarthest);
        }
    }
    std::vector<Box> walls, floors;
    for (const Box& box : level.boxes) {
        if (box.max.x < around.min.x || box.min.x > around.max.x || box.max.z < around.min.z || box.min.z > around.max.z) continue;
        if (std::abs(box.max.y - height) < kSameFloor) floors.push_back(box);
        if (box.min.y < height + 0.1f && box.max.y > height + kWall) walls.push_back(box);
    }

    Storey storey{height, static_cast<int>(std::floor(around.min.x / kSquare)), static_cast<int>(std::floor(around.min.z / kSquare)), 0, 0, {}};
    storey.columns = static_cast<int>(std::ceil(around.max.x / kSquare)) - storey.left + 1;
    storey.rows = static_cast<int>(std::ceil(around.max.z / kSquare)) - storey.front + 1;
    storey.ways.assign(static_cast<std::size_t>(storey.columns) * storey.rows, -1.0f);
    const auto place = [&](int index) {
        return std::pair{(storey.left + index % storey.columns) * kSquare, (storey.front + index / storey.columns) * kSquare};
    };
    const auto free = [&](int index) {
        const auto [x, z] = place(index);
        const Vec3 corner{x, 0, z};
        const auto under = [corner](const Box& box) { return covers(box, corner.x, corner.z); };
        return std::any_of(floors.begin(), floors.end(), under) && std::none_of(walls.begin(), walls.end(), under);
    };

    using Step = std::pair<float, int>;  // the way, the corner
    std::priority_queue<Step, std::vector<Step>, std::greater<>> next;
    for (const Source& source : here) {
        const Vec3 bowl = source.bowl();
        const int column = static_cast<int>(std::lround(bowl.x / kSquare)) - storey.left, row = static_cast<int>(std::lround(bowl.z / kSquare)) - storey.front;
        next.push({0.0f, row * storey.columns + column});
    }
    std::vector<char> seen(storey.ways.size(), 0);
    while (!next.empty()) {
        const auto [way, index] = next.top();
        next.pop();
        if (seen[index]) continue;
        seen[index] = 1;
        if (!free(index)) continue;
        storey.ways[index] = way;
        const int column = index % storey.columns, row = index / storey.columns;
        for (int z = -1; z <= 1; ++z)
            for (int x = -1; x <= 1; ++x) {
                const int c = column + x, r = row + z;
                const float further = way + kSquare * std::sqrt(static_cast<float>(x * x + z * z));
                if (c < 0 || r < 0 || c >= storey.columns || r >= storey.rows || further > kFarthest) continue;
                if (!seen[r * storey.columns + c]) next.push({further, r * storey.columns + c});
            }
    }
    draw(storey);
    storeys_.push_back(std::move(storey));
}

// A square is drawn as soon as one of its corners can be wet: the water touches the walls.
void Flood::draw(const Storey& storey) {
    std::vector<std::int32_t> numbers(storey.ways.size(), -1);
    const auto corner = [&](int column, int row, float otherwise) {
        std::int32_t& number = numbers[static_cast<std::size_t>(row) * storey.columns + column];
        if (number >= 0) return number;
        number = static_cast<std::int32_t>(mesh_.places.size());
        const float way = storey.way(column, row);
        mesh_.places.push_back({(storey.left + column) * kSquare, storey.height, (storey.front + row) * kSquare});
        mesh_.ways.push_back(way < 0 ? otherwise : way);
        return number;
    };
    for (int row = 0; row + 1 < storey.rows; ++row)
        for (int column = 0; column + 1 < storey.columns; ++column) {
            float farthest = -1;
            for (const auto& [c, r] : {std::pair{0, 0}, {1, 0}, {0, 1}, {1, 1}}) farthest = std::max(farthest, storey.way(column + c, row + r));
            if (farthest < 0) continue;
            const std::int32_t a = corner(column, row, farthest), b = corner(column + 1, row, farthest);
            const std::int32_t c = corner(column, row + 1, farthest), d = corner(column + 1, row + 1, farthest);
            mesh_.triangles.insert(mesh_.triangles.end(), {a, b, c, b, d, c});
        }
}

bool Flood::wet(Vec3 feet, float elapsed) const {
    for (const Storey& storey : storeys_) {
        if (feet.y < storey.height - kSole || feet.y > storey.height + kSole) continue;
        const float way = storey.way(static_cast<int>(std::lround(feet.x / kSquare)) - storey.left, static_cast<int>(std::lround(feet.z / kSquare)) - storey.front);
        if (way >= 0 && way < reach(elapsed)) return true;
    }
    return false;
}

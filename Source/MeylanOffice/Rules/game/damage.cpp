#include "game/damage.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kFarthest = 0.25f;  // what is left at the end

}  // namespace

int Damage::at(float distance, bool in_head) const {
    const float gone = far > near ? std::clamp((distance - near) / (far - near), 0.0f, 1.0f) : 0.0f;
    return static_cast<int>(std::lround(static_cast<float>(in_head ? head : body) * (1 - gone * (1 - kFarthest))));
}

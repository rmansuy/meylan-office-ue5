#pragma once

#include "core/camera.h"

// The picture behind the first screen: slowly around the building, seen from above.
class TitleView {
public:
    static Camera camera(float seconds);
};

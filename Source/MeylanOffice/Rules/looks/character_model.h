#pragma once

#include <optional>
#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/lolo.h"

// The heads of the characters, as boxes with round edges around the feet, looking towards -Z.
// Their bodies are the mannequins of Unreal.
class CharacterModel {
public:
    static CharacterModel hacker();
    static CharacterModel lolo();

    // Where Lolo's body goes in the office.
    static Mat4 place(const Lolo& lolo, bool carried);

    const std::vector<Box>& boxes() const { return boxes_; }
    // The head whose front shows the picture of the face, if there is one.
    const std::optional<Box>& face() const { return face_; }

private:
    void add(Vec3 center, Vec3 size, Vec3 color, Surface surface = {}, float round = 0);  // round: radius of the edges

    std::vector<Box> boxes_;
    std::optional<Box> face_;
};

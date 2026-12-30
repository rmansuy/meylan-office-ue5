#pragma once

#include <optional>
#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/hacker_spec.h"
#include "game/lolo.h"

// The heads of the characters and what they wear on the chest, as boxes with round edges, looking
// towards -Z with the feet at 0. Their bodies are the mannequins of Unreal.
class CharacterModel {
public:
    static CharacterModel hacker(HackerKind kind);
    static CharacterModel lolo();

    // Where Lolo's body goes in the office.
    static Mat4 place(const Lolo& lolo, bool carried);

    const std::vector<Box>& boxes() const { return boxes_; }
    const std::vector<Box>& chest() const { return chest_; }
    Vec3 clothes() const { return clothes_; }  // color of the body
    // The head whose front shows the picture of the face, if there is one.
    const std::optional<Box>& face() const { return face_; }

private:
    void add(Vec3 center, Vec3 size, Vec3 color, Surface surface = {}, float round = 0);  // round: radius of the edges

    void wear(Vec3 center, Vec3 size, Vec3 color, Surface surface = {}, float round = 0);  // on the chest
    void add_hood(Vec3 cloth, Vec3 eyes);
    void dress_brute();
    void dress_boss();

    std::vector<Box> boxes_, chest_;
    Vec3 clothes_;
    std::optional<Box> face_;
};

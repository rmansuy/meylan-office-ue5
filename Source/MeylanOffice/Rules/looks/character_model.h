#pragma once

#include <vector>

#include "core/mat4.h"
#include "game/box.h"
#include "game/hacker_spec.h"
#include "game/lolo.h"
#include "looks/head_model.h"

// What the characters wear on the head and on the chest, as boxes with round edges, looking towards -Z
// with the feet at 0. Their bodies are in Content/Characters/People.
class CharacterModel {
public:
    static CharacterModel hacker(HackerKind kind);
    static CharacterModel lolo();
    static CharacterModel player(bool rescuer = false);  // a helmet, for the motorbike

    // Where Lolo's body goes in the office.
    static Mat4 place(const Lolo& lolo, bool carried);

    const std::vector<Box>& boxes() const { return boxes_; }
    const std::vector<Box>& chest() const { return chest_; }
    // The head that shows the picture of the face; none for the ones who keep the head of their body.
    const std::vector<HeadModel::Corner>* head() const { return head_; }

private:
    void add(Vec3 center, Vec3 size, Vec3 color, Surface surface = {}, float round = 0);  // round: radius of the edges

    void wear(Vec3 center, Vec3 size, Vec3 color, Surface surface = {}, float round = 0);  // on the chest
    void add_eyes(Vec3 color);
    void dress_boss();

    std::vector<Box> boxes_, chest_;
    const std::vector<HeadModel::Corner>* head_ = nullptr;
};

#include "game/events.h"

#include "game/archive.h"

namespace {

constexpr std::size_t kMost = 120;  // of each kind, between two packets

void sync_hit(Archive& data, Hit& hit) {
    data.sync(hit.place);
    data.sync_way(hit.out);
    data.sync_way(hit.direction);
    data.sync_choice(hit.kind, static_cast<HitKind>(static_cast<int>(HitKind::Hacker) + 1));
    for (int axis = 0; axis < 3; ++axis) data.sync_part(hit.color[axis]);
    bool pane = hit.pane.has_value();
    data.sync(pane);
    if (!pane) return;
    if (!hit.pane) hit.pane.emplace();
    data.sync(hit.pane->min);
    data.sync(hit.pane->max);
    for (int axis = 0; axis < 3; ++axis) data.sync_part(hit.pane->color[axis]);
    hit.pane->glass = true;
}

void sync_shot(Archive& data, Gunshot& shot) {
    data.sync(shot.from);
    data.sync(shot.to);
    data.sync_way(shot.direction);
    data.sync_short(shot.damage);
    data.sync_short(shot.hacker);
    data.sync_choice(shot.weapon, WeaponKind::Count);
}

template <typename One, typename Sync>
void sync_all(Archive& data, std::vector<One>& all, Sync sync) {
    all.resize(data.sync_count(all.size(), kMost));
    for (One& one : all) sync(data, one);
}

}  // namespace

void Events::add(const Events& more) {
    hits.insert(hits.end(), more.hits.begin(), more.hits.end());
    stray.insert(stray.end(), more.stray.begin(), more.stray.end());
    gunfire.insert(gunfire.end(), more.gunfire.begin(), more.gunfire.end());
    blasts.insert(blasts.end(), more.blasts.begin(), more.blasts.end());
    punched = punched || more.punched;
}

void Events::sync(Archive& data) {
    sync_all(data, hits, sync_hit);
    sync_all(data, stray, sync_hit);
    sync_all(data, gunfire, sync_shot);
    sync_all(data, blasts, [](Archive& all, Vec3& place) { all.sync(place); });
    data.sync(punched);
}

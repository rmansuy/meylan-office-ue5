#include "game/command.h"

#include <algorithm>

#include "game/archive.h"

void Command::sync(Archive& data) {
    data.sync(seconds);
    data.sync(seen);
    data.sync(controls.strafe);
    data.sync(controls.advance);
    data.sync(controls.turn);
    data.sync(controls.look_up);
    bool* const keys[] = {&controls.jump, &controls.run, &controls.shoot, &controls.reload, &controls.grenade};
    std::uint8_t down = 0;
    for (int i = 0; i < 5; ++i) down |= static_cast<std::uint8_t>(*keys[i] << i);
    data.sync(down);
    for (int i = 0; i < 5; ++i) *keys[i] = (down >> i & 1) != 0;
    // The weapon to take, or Count for none.
    WeaponKind take = controls.take.value_or(WeaponKind::Count);
    data.sync_choice(take, static_cast<WeaponKind>(static_cast<int>(WeaponKind::Count) + 1));
    controls.take = take == WeaponKind::Count ? std::nullopt : std::optional(take);
    data.sync_short(controls.next_weapon);
    if (!data.reading()) return;
    seconds = std::clamp(seconds, 0.0f, kLongest);
    controls.strafe = std::clamp(controls.strafe, -1.0f, 1.0f);
    controls.advance = std::clamp(controls.advance, -1.0f, 1.0f);
    controls.next_weapon = std::clamp(controls.next_weapon, -1, 1);
}

std::vector<Command> Command::split(const Controls& controls, float seconds, float seen) {
    std::vector<Command> all{{controls, std::min(seconds, kLongest), seen}};
    Controls then = controls;
    then.turn = then.look_up = 0;
    then.grenade = then.restart = false;
    then.next_weapon = 0;
    for (float left = seconds - kLongest; left > 0; left -= kLongest) all.push_back({then, std::min(left, kLongest), seen});
    return all;
}

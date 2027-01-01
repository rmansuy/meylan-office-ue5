// The night that falls during the game.

#include <cmath>

#include "game/daylight.h"
#include "game/game.h"
#include "support.h"
#include "tests.h"

namespace {

void each_wave_is_later() {
    const int waves = Mission::waves();
    CHECK(Daylight::of_wave(0, waves) == 0 && Daylight::of_wave(1, waves) == 0);
    for (int wave = 1; wave < waves; ++wave) {
        const Daylight now(Daylight::of_wave(wave, waves)), next(Daylight::of_wave(wave + 1, waves));
        CHECK(next.night() > now.night() && next.to_sun().y < now.to_sun().y);
    }
    CHECK(Daylight(Daylight::of_wave(waves - 1, waves)).to_sun().y > 0);  // the sun is there until the last one
}

void the_last_wave_is_not_black() {
    const Daylight last(Daylight::kDusk), won(1), day(0);
    CHECK(Daylight::of_wave(Mission::waves(), Mission::waves()) == Daylight::kDusk);
    CHECK(last.to_sun().y < 0 && last.to_sun().y > -0.1f);  // just under the horizon: the sky still has some light
    CHECK(last.moon() > 0.99f && last.stars() < 0.5f);
    CHECK(won.to_sun().y < -0.3f && won.stars() > 0.99f && won.moon() > 0.2f && won.moon() < last.moon());
    CHECK(day.moon() == 0 && day.stars() == 0);
    for (const Daylight& time : {day, last, won})
        CHECK(std::abs(dot(time.to_sun(), time.to_sun()) - 1) < 1e-4f && time.to_moon().y > 0.4f);
}

void the_sun_goes_slowly() {
    Daylight day;
    day.go_to(0.5f, 0.1f, 1);
    CHECK(std::abs(day.night() - 0.1f) < 1e-5f);
    for (int i = 0; i < 10; ++i) day.go_to(0.5f, 0.1f, 1);
    CHECK(day.night() == 0.5f);

    Game game(meylan(), 1);
    play(game, {}, 1);
    Daylight again(1);
    again.follow(game, kStep);
    CHECK(again.night() == 0);  // a new game begins in the afternoon
}

}  // namespace

void daylight_tests() {
    each_wave_is_later();
    the_last_wave_is_not_black();
    the_sun_goes_slowly();
}

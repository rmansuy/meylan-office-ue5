// The end of a game that is won.

#include <cmath>

#include "game/music_director.h"
#include "game/ride.h"
#include "game/sound_director.h"
#include "looks/motorbike_model.h"
#include "support.h"
#include "tests.h"

namespace {

void they_leave_after_the_words() {
    Ride ride(meylan());
    CHECK(!ride.coming() && !ride.on());
    int begins = 0;
    float before = 0, fastest = 0;
    for (float t = 0; t < Ride::kMessage + 40; t += kStep) {
        ride.update(kStep);
        begins += ride.begins();
        CHECK(ride.coming() && ride.rolled() >= before);
        if (ride.time() < Ride::kLeaves) CHECK(ride.rolled() == 0);
        fastest = std::max(fastest, (ride.rolled() - before) / kStep);
        before = ride.rolled();
    }
    CHECK(begins == 1 && ride.over());
    CHECK(fastest > 7 && fastest < 11);
    CHECK(ride.place().x > 150 && ride.place().x < 188);  // still on the road
}

void it_is_dark_between_the_office_and_the_road() {
    Ride ride(meylan());
    CHECK(ride.dark() == 0);
    float before = 0;
    for (float t = 0; t < Ride::kMessage - 2; t += kStep) ride.update(kStep);
    CHECK(ride.dark() == 0);  // time to see that the game is won
    for (; !ride.on(); ride.update(kStep)) {
        CHECK(ride.dark() >= before && ride.dark() - before < 0.06f);
        before = ride.dark();
    }
    CHECK(before > 0.98f && ride.dark() == 1);  // when the picture changes
    for (before = 1; ride.time() < Ride::kLeaves - 1; ride.update(kStep)) {
        CHECK(ride.dark() <= before && before - ride.dark() < 0.06f);
        before = ride.dark();
    }
    CHECK(ride.dark() == 0);  // all is seen before they leave
}

void the_picture_follows_them() {
    Ride ride(meylan());
    ride.update(Ride::kMessage);
    for (; ride.time() < Ride::kEnd; ride.update(0.1f)) {
        const Camera eyes = ride.camera();
        const Vec3 way = ride.place() + Vec3{0, 1, 0} - eyes.position;
        const float far = std::sqrt(dot(way, way));
        CHECK(far > 1.5f && dot(way, eyes.forward()) / far > 0.9f);
        for (const Box& wall : meylan().solids()) CHECK(!wall.overlaps(eyes.position, eyes.position));
    }
}

void no_road_no_ride() {
    Ride ride(office());
    ride.update(100);
    CHECK(!ride.coming() && !ride.on());
}

void the_motorbike_stands_on_its_wheels() {
    Ride ride(meylan());
    ride.update(Ride::kMessage + 1);
    const MotorbikeModel model(ride);
    CHECK(model.parts().size() == 6);
    float lowest = 1e9f;
    for (const MotorbikeModel::Part& part : model.parts())
        if (part.triangles)
            for (const ModelVertex& corner : *part.triangles) {
                const auto& m = part.placement.m;
                lowest = std::min(lowest, m[1] * corner.position.x + m[5] * corner.position.y + m[9] * corner.position.z + m[13]);
            }
    CHECK(std::abs(lowest - ride.place().y) < 0.01f);
}

}  // namespace

void ride_tests() {
    they_leave_after_the_words();
    it_is_dark_between_the_office_and_the_road();
    the_picture_follows_them();
    no_road_no_ride();
    the_motorbike_stands_on_its_wheels();
}

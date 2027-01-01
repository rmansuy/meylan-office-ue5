#include "game/archive.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace {

constexpr float kFarthest = 100000;  // no number of the game is larger

}  // namespace

Archive::Archive(Bytes bytes) : bytes_(std::move(bytes)), reading_(true) {}

// All the computers the game runs on write the bytes of a number in the same order.
template <typename Value>
void Archive::raw(Value& value) {
    if (reading_) {
        if (bytes_.size() - next_ < sizeof(Value)) throw std::runtime_error("a packet is too short");
        std::memcpy(&value, bytes_.data() + next_, sizeof(Value));
        next_ += sizeof(Value);
        return;
    }
    const std::size_t end = bytes_.size();
    bytes_.resize(end + sizeof(Value));
    std::memcpy(bytes_.data() + end, &value, sizeof(Value));
}

std::uint8_t Archive::checked(std::uint8_t number, std::uint8_t count) {
    if (number >= count) throw std::runtime_error("a packet has an unknown choice");
    return number;
}

void Archive::sync(std::uint8_t& value) { raw(value); }
void Archive::sync(std::uint16_t& value) { raw(value); }
void Archive::sync(std::uint32_t& value) { raw(value); }
void Archive::sync(int& value) { raw(value); }

void Archive::sync(bool& value) {
    std::uint8_t byte = value;
    raw(byte);
    value = byte != 0;
}

void Archive::sync(float& value) {
    raw(value);
    if (reading_ && !(std::abs(value) <= kFarthest)) throw std::runtime_error("a packet has an impossible number");
}

void Archive::sync(Vec3& value) {
    sync(value.x);
    sync(value.y);
    sync(value.z);
}

void Archive::sync_part(float& value) {
    auto byte = static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255));
    raw(byte);
    value = static_cast<float>(byte) / 255;
}

void Archive::sync_short(int& value) {
    auto two = static_cast<std::int16_t>(std::clamp(value, -32768, 32767));
    raw(two);
    value = two;
}

void Archive::sync_way(Vec3& value) {
    for (int axis = 0; axis < 3; ++axis) {
        int part = static_cast<int>(std::lround(std::clamp(value[axis], -1.0f, 1.0f) * 32767));
        sync_short(part);
        if (reading_) value[axis] = static_cast<float>(part) / 32767;
    }
}

std::size_t Archive::sync_count(std::size_t count, std::size_t most) {
    auto two = static_cast<std::uint16_t>(std::min(count, most));
    raw(two);
    if (two > most) throw std::runtime_error("a packet has too long a list");
    return two;
}

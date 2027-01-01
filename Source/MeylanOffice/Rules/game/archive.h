#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/vec3.h"

// Bytes to send to another computer, or that come from it. The same function of a class writes what it
// holds or reads it again, so that both are always in the same order.
// Reading throws std::runtime_error when the bytes make no sense: anybody can send anything.
class Archive {
public:
    using Bytes = std::vector<std::uint8_t>;

    Archive() = default;                 // to write
    explicit Archive(Bytes bytes);       // to read

    bool reading() const { return reading_; }
    bool over() const { return next_ == bytes_.size(); }  // all is read
    const Bytes& bytes() const { return bytes_; }

    void sync(bool& value);
    void sync(std::uint8_t& value);
    void sync(std::uint16_t& value);
    void sync(std::uint32_t& value);
    void sync(int& value);
    void sync(float& value);
    void sync(Vec3& value);
    void sync_part(float& value);   // from 0 to 1, in one byte
    void sync_short(int& value);    // from -32768 to 32767, in two bytes
    void sync_way(Vec3& value);     // of length 1, in six bytes
    std::size_t sync_count(std::size_t count, std::size_t most);  // of a list; returns the one read, or the same

    // One of the values of an enum, from 0 to count - 1.
    template <typename Choice>
    void sync_choice(Choice& value, Choice count) {
        auto number = static_cast<std::uint8_t>(value);
        sync(number);
        value = static_cast<Choice>(checked(number, static_cast<std::uint8_t>(count)));
    }

private:
    static std::uint8_t checked(std::uint8_t number, std::uint8_t count);
    template <typename Value>
    void raw(Value& value);

    Bytes bytes_;
    std::size_t next_ = 0;
    bool reading_ = false;
};

// SPDX-License-Identifier: GPL-3.0-only
// Freestanding views for Quest source units. No STL runtime, game pointers,
// global constructors or allocator shared across the PRX boundary.
#pragma once
namespace quest {
struct FastColor { float r, g, b, a; };
struct BasicBeatmapEventData {
    struct { int value__; } basicBeatmapEventType;
    int value;
    float time;
    void *klass = nullptr;
};
template<class T> struct span {
    T *data;
    unsigned count;
    T *begin() const { return data; }
    T *end() const { return data + count; }
    unsigned size() const { return count; }
};
struct empty {};
inline constexpr empty nullopt{};
template<class T> struct optional {
    T value;
    bool present;
    constexpr optional(empty) : value{}, present(false) {}
    constexpr optional(T v) : value(v), present(true) {}
    explicit operator bool() const { return present; }
    const T &operator*() const { return value; }
};
template<class T> optional<T> make_optional(T v) { return v; }
template<class A, class B> struct pair { A first; B second; };
}

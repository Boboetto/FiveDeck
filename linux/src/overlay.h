// SPDX-License-Identifier: GPL-3.0-or-later
// A 1920x1080 picture (RGBA, premultiplied) laid over the animated scene. Drawn by one thread, shown by another.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <vector>
struct Look { // what the scene glides towards
    float night = 0, day = 0;                       // the hour: both 0 is the sunset
    float bar[4] = {0, 0, 0, 0};                    // the mark behind the chosen row: x, y, width, height
    float tint[4] = {1, 1, 1, 1};                   // its colour; the last one: 1 a brush stroke, 0 a plain box
};
class Overlay {
public:
    static constexpr unsigned Width = 1920, Height = 1080;
    void set(const void* pixels, int pitch, const Look& look, bool entrance) {
        std::lock_guard guard(lock_);
        for (unsigned y = 0; y < Height; ++y) std::memcpy(&pixels_[y * Width], static_cast<const char*>(pixels) + y * unsigned(pitch), Width * 4);
        look_ = look; entrance_ |= entrance; changed_ = true;
    }
    bool copy(void* to) { // true when there is something new
        std::lock_guard guard(lock_);
        if (!changed_) return false;
        std::memcpy(to, pixels_.data(), pixels_.size() * 4); changed_ = false; return true;
    }
    Look look(bool& entrance) { std::lock_guard guard(lock_); entrance = entrance_; entrance_ = false; return look_; }
    void finish() { finished_ = true; }
    bool finished() const { return finished_; }
private:
    std::mutex lock_; std::vector<std::uint32_t> pixels_ = std::vector<std::uint32_t>(Width * Height); Look look_; bool changed_ = true, entrance_ = true; std::atomic<bool> finished_{false};
};

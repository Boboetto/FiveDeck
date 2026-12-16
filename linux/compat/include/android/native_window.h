// SPDX-License-Identifier: GPL-3.0-or-later
// Linux replacement: the runtime only passes the pointer around, the Vulkan shim reads it.
#pragma once
#include <atomic>
struct SDL_Window;
struct ANativeWindow {
    SDL_Window* sdl = nullptr;
    std::atomic<int> width{0}, height{0}; // pixels, kept current by the launcher's event loop
};

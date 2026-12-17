// SPDX-License-Identifier: GPL-3.0-or-later
// fivepocket-linux: opens a window, hands it with the controller and the Vulkan loader to the game library and runs it.
//   fivepocket-linux --selftest [SECONDS]            window + Vulkan + audio + controller, no game needed
//   fivepocket-linux FILES_DIR RUN_ID LIBRARY        the game: FILES_DIR/private-trace/run-RUN_ID/arguments.bin
#include "huge_text.h"
#include "home.h"
#include "private_trace_api.h"
#include "private_trace_arguments.h"
#include <aaudio/AAudio.h>
#include <android/native_window.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

int runSelfTest(ANativeWindow& window, void* vulkan, double seconds); // selftest.cpp
int runScene(ANativeWindow& window, void* vulkan, double seconds, float shade, Overlay* overlay); // scene.cpp

namespace {
ANativeWindow window;
std::atomic<bool> finished{false};
std::atomic<int> result{0};

// The controller: written by the event thread, read by guest threads.
class Pad {
public:
    bool log = false; // --selftest: prints every button change
    void refresh(SDL_Gamepad* pad) {
        recomp::input::GamepadState now;
        if (pad) {
            static constexpr struct { SDL_GamepadButton from; unsigned to; } Map[] = {
                {SDL_GAMEPAD_BUTTON_DPAD_UP, 0x0001}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0x0002}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0x0004},
                {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0x0008}, {SDL_GAMEPAD_BUTTON_START, 0x0010}, {SDL_GAMEPAD_BUTTON_BACK, 0x0020},
                {SDL_GAMEPAD_BUTTON_LEFT_STICK, 0x0040}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, 0x0080},
                {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0x0100}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0x0200},
                {SDL_GAMEPAD_BUTTON_SOUTH, 0x1000}, {SDL_GAMEPAD_BUTTON_EAST, 0x2000}, {SDL_GAMEPAD_BUTTON_WEST, 0x4000},
                {SDL_GAMEPAD_BUTTON_NORTH, 0x8000}};
            unsigned buttons = 0;
            for (const auto& b : Map) if (SDL_GetGamepadButton(pad, b.from)) buttons |= b.to;
            now.buttons = std::uint16_t(buttons);
            const auto trigger = [&](SDL_GamepadAxis a) { return std::uint8_t(std::max<int>(SDL_GetGamepadAxis(pad, a), 0) * 255 / 32767); };
            now.leftTrigger = trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
            now.rightTrigger = trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
            now.leftX = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
            now.rightX = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
            now.leftY = std::int16_t(~SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY)); // SDL: down is positive; Xbox: up is
            now.rightY = std::int16_t(~SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY));
        }
        // Tests: FIVEDECK_TEST_PAD names a file "LX LY RX RY BUTTONS LT RT" that is followed while it changes; FIVEDECK_TEST_TURN swings the camera from that second on
        static const char* const turn = std::getenv("FIVEDECK_TEST_TURN"); static const char* const script = std::getenv("FIVEDECK_TEST_PAD");
        if (turn) if (const double t = SDL_GetTicks() / 1000.0 - std::atof(turn); t > 0) now.rightX = std::int16_t(24000 * std::sin(t * .8));
        if (script) if (std::FILE* f = std::fopen(script, "r")) {
            int v[7]{}; if (std::fscanf(f, "%d %d %d %d %d %d %d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6) >= 4) { if (v[0] || v[1]) { now.leftX = std::int16_t(v[0]); now.leftY = std::int16_t(v[1]); } if (v[2] || v[3]) { now.rightX = std::int16_t(v[2]); now.rightY = std::int16_t(v[3]); } now.buttons |= std::uint16_t(v[4]); if (v[5]) now.leftTrigger = std::uint8_t(v[5]); if (v[6]) now.rightTrigger = std::uint8_t(v[6]); }
            std::fclose(f);
        }
        std::lock_guard guard(lock_);
        now.packet = state_.packet;
        if (std::memcmp(&now, &state_, sizeof now) || connected_ != (pad != nullptr)) ++now.packet;
        if (log && now.packet != state_.packet && now.buttons != state_.buttons)
            std::fprintf(stderr, "buttons=%04x LT=%u RT=%u L=%d,%d R=%d,%d\n", now.buttons, now.leftTrigger, now.rightTrigger,
                         now.leftX, now.leftY, now.rightX, now.rightY);
        state_ = now;
        connected_ = pad != nullptr;
    }
    int read(std::uint32_t user, recomp::input::GamepadState* out) {
        if (!out) return -1;
        std::lock_guard guard(lock_);
        if (user != 0 || !connected_) return 0;
        *out = state_;
        return 1;
    }
    int capabilities(std::uint32_t user, recomp::input::GamepadState* out) {
        if (!out) return -1;
        std::lock_guard guard(lock_);
        if (user != 0 || !connected_) return 0;
        *out = {};
        out->buttons = 0xF3FF;
        out->leftTrigger = out->rightTrigger = 255;
        out->leftX = out->leftY = out->rightX = out->rightY = 32767;
        return 1;
    }
private:
    std::mutex lock_;
    recomp::input::GamepadState state_;
    bool connected_ = false;
} pad;

void updateSize() {
    int w = 0, h = 0;
    if (SDL_GetWindowSizeInPixels(window.sdl, &w, &h)) { window.width = w; window.height = h; }
}

int runGame(const std::string& files, const std::string& id, const std::string& path, void* vulkan, int mode) {
    const std::string root = files + "/private-trace";
    std::ifstream in(root + "/run-" + id + "/arguments.bin", std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), {});
    std::vector<std::string> arguments;
    if (!recomp::private_trace::parseArguments(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size(), root, id, arguments)) {
        std::fprintf(stderr, "arguments.bin refused (missing, or not in the loader's form)\n");
        return 2;
    }
    void* library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!library) { std::fprintf(stderr, "game library: %s\n", dlerror()); return 2; }
    fivedeck::hugeText(library);
    if (auto offer = reinterpret_cast<int (*)(void*)>(dlsym(library, "recomp_vk_loader_v1")); !offer || offer(vulkan) != 1) {
        std::fprintf(stderr, "the game library did not take the Vulkan loader\n");
        return 2;
    }
    if (mode) { // 0 story (never asked: the library's default), 1 sandbox, 3 online on this console only
        const auto play = reinterpret_cast<int (*)(int)>(dlsym(library, "recomp_play_mode_v1"));
        if (!play || play(mode) != 0) { std::fprintf(stderr, "the game library refuses this play mode\n"); return 2; }
    }
    const auto entry = reinterpret_cast<decltype(&recomp_run_private_trace_v6)>(dlsym(library, "recomp_run_private_trace_v6"));
    if (!entry) { std::fprintf(stderr, "recomp_run_private_trace_v6 is missing\n"); return 2; }
    std::vector<char*> argv;
    for (auto& a : arguments) argv.push_back(a.data());
    argv.push_back(nullptr);
    RecompPrivateTraceCallbacksV6 c{};
    c.structureBytes = sizeof c; c.version = 6;
    c.input.structureBytes = sizeof c.input; c.input.version = 5;
    c.input.display.structureBytes = sizeof c.input.display; c.input.display.version = 4;
    // The slow path (pictures through the CPU) is not offered: direct present must be on (diag-direct-present).
    c.input.display.orderedRgba = [](void*, std::uint32_t, const std::uint8_t*, std::uint32_t, std::uint32_t, std::uint32_t) noexcept { return 0; };
    c.input.gamepadState = [](void*, std::uint32_t user, recomp::input::GamepadState* s) noexcept { return pad.read(user, s); };
    c.input.gamepadCapabilities = [](void*, std::uint32_t user, recomp::input::GamepadState* s) noexcept { return pad.capabilities(user, s); };
    c.acquireWindow = [](void*, std::uint64_t* generation) noexcept { if (generation) *generation = 1; return &window; };
    c.releaseWindow = [](void*, ANativeWindow*) noexcept {};
    c.windowGeneration = [](void*) noexcept { return std::uint64_t(1); };
    return entry(int(arguments.size()), argv.data(), &c);
}
}

int main(int argc, char** argv) {
    const bool selfTest = argc >= 2 && !std::strcmp(argv[1], "--selftest");
    const bool scene = argc >= 2 && !std::strcmp(argv[1], "--scene");
    if (!selfTest && !scene && argc != 4 && argc != 5) {
        std::fprintf(stderr, "usage: %s --selftest [SECONDS] | FILES_DIR RUN_ID LIBRARY [story|sandbox|online]\n", argv[0]);
        return 2;
    }
    const char* modeName = !selfTest && !scene && argc == 5 ? argv[4] : "story";
    const int mode = !std::strcmp(modeName, "story") ? 0 : !std::strcmp(modeName, "sandbox") ? 1 : !std::strcmp(modeName, "online") ? 3 : !std::strcmp(modeName, "menu") ? 0 : -1;
    if (mode < 0) { std::fprintf(stderr, "unknown play mode: %s\n", modeName); return 2; }
    if (mode && !hasStorySave(argv[1])) { std::fprintf(stderr, "%s needs a story save to start from: play the story until its first save\n", modeName); return 3; }
    const bool launcher = argc == 5 && !std::strcmp(modeName, "menu"); // FILES_DIR RUN_ID LIBRARY menu: the home screen, which then starts the game
    // Mesa's Turnip driver draws each pass in tiles or straight to memory. Its usual guess picks the slow way for many of this game's passes
    // (GPU time 12 ms or 30 to 100 ms for the same scene); "profiled" measures both. A value set from outside stays.
    setenv("TU_AUTOTUNE_ALGO", "profiled", 0);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512"); // the runtime keeps about 2048 frames queued: four periods
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) { std::fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    std::fprintf(stderr, "video driver: %s\n", SDL_GetCurrentVideoDriver());
    int joysticks = 0;
    if (SDL_JoystickID* ids = SDL_GetJoysticks(&joysticks)) {
        for (int i = 0; i < joysticks; ++i)
            std::fprintf(stderr, "joystick: %s %04x:%04x gamepad=%d\n", SDL_GetJoystickNameForID(ids[i]), SDL_GetJoystickVendorForID(ids[i]),
                         SDL_GetJoystickProductForID(ids[i]), int(SDL_IsGamepad(ids[i])));
        SDL_free(ids);
    }
    if (!joysticks) std::fprintf(stderr, "joystick: none\n");
    window.sdl = SDL_CreateWindow("FivePocket", 1280, 720, SDL_WINDOW_VULKAN | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window.sdl) { std::fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }
    SDL_HideCursor();
    SDL_DisableScreenSaver();
    SDL_SyncWindow(window.sdl);
    updateSize();
    const char* base = SDL_GetBasePath();
    const std::string shim = std::string(base ? base : "./") + "libfivepocket_vk.so";
    void* vulkan = dlopen(shim.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!vulkan) { std::fprintf(stderr, "Vulkan shim: %s\n", dlerror()); return 1; }

    Overlay overlay; std::unique_ptr<Home> home;
    if (launcher) { home = std::make_unique<Home>(argv[1], std::string(base ? base : "./") + "../assets", overlay); if (!home->ready()) return 1; }
    std::thread worker([&] {
        result = scene ? runScene(window, vulkan, argc >= 3 ? std::atof(argv[2]) : 10.0, argc >= 4 ? float(std::atof(argv[3])) : 1.0f, nullptr) : launcher ? runScene(window, vulkan, 1e9, 1.0f, &overlay) : selfTest ? runSelfTest(window, vulkan, argc >= 3 ? std::atof(argv[2]) : 5.0)
                          : runGame(argv[1], argv[2], argv[3], vulkan, mode);
        finished = true;
    });
    pad.log = selfTest;
    SDL_Gamepad* active = nullptr;
    while (!finished) {
        SDL_Event e;
        while (SDL_WaitEventTimeout(&e, 4)) {
            if (e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) updateSize();
            else if (e.type == SDL_EVENT_GAMEPAD_ADDED && !active) {
                active = SDL_OpenGamepad(e.gdevice.which);
                if (active) std::fprintf(stderr, "controller: %s\n", SDL_GetGamepadName(active));
            } else if (e.type == SDL_EVENT_GAMEPAD_REMOVED && active && e.gdevice.which == SDL_GetGamepadID(active)) {
                SDL_CloseGamepad(active);
                active = nullptr;
            } else if (e.type == SDL_EVENT_QUIT) {
                // Closed by the player, not by a driver that failed: the next start may use the saved pipelines (runtime/pipeline_cache_store.h, GUARD)
                if (!selfTest && !scene && !home) SDL_RemovePath((std::string(argv[1]) + "/private-trace/pipeline-cache.loading").c_str());
                std::fflush(nullptr);
                std::_Exit(0); // the library runs one game per process and has no stop call; Android ends the process too
            }
            if (home) home->event(e);
            pad.refresh(active);
        }
        if (std::getenv("FIVEDECK_TEST_PAD") || std::getenv("FIVEDECK_TEST_TURN")) pad.refresh(active); // (a test's input comes without events)
    }
    worker.join();
    if (active) SDL_CloseGamepad(active);
    if (home) {
        const std::string choice = home->choice(); home.reset(); SDL_DestroyWindow(window.sdl); SDL_Quit();
        if (result != 0 || choice.empty() || choice == "exit") return result;
        argv[4] = const_cast<char*>(choice.c_str()); execv("/proc/self/exe", argv); // a fresh process: the library runs one game per process
        std::perror("restart"); return 1;
    }
    if (selfTest || scene) { SDL_DestroyWindow(window.sdl); SDL_Quit(); return result; }
    std::fprintf(stderr, "the game library returned %d\n", result.load());
    std::fflush(nullptr);
    std::_Exit(result); // (its threads may still hold the window)
}

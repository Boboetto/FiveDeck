// SPDX-License-Identifier: GPL-3.0-or-later
// The few NDK functions the game library imports, implemented for desktop Linux (glibc + SDL3).
#include <aaudio/AAudio.h>
#include <android/log.h>
#include <android/sharedmem.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <new>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

extern "C" int __android_log_vprint(int priority, const char* tag, const char* format, va_list arguments) {
    static constexpr char Letters[] = "??VDIWEFS";
    char line[4096];
    int at = std::snprintf(line, sizeof line, "%c/%s: ", Letters[std::clamp(priority, 0, 8)], tag ? tag : "");
    at = std::clamp(at, 0, int(sizeof line) - 2);
    const int body = std::vsnprintf(line + at, sizeof line - 1 - std::size_t(at), format, arguments);
    if (body < 0) return body;
    at = std::min(at + body, int(sizeof line) - 2);
    line[at++] = '\n';
    return int(std::fwrite(line, 1, std::size_t(at), stderr)); // one call per line: lines of different threads stay whole
}
extern "C" int __android_log_print(int priority, const char* tag, const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    const int n = __android_log_vprint(priority, tag, format, arguments);
    va_end(arguments);
    return n;
}
extern "C" int __android_log_write(int priority, const char* tag, const char* text) {
    return __android_log_print(priority, tag, "%s", text ? text : "");
}

extern "C" int ASharedMemory_create(const char* name, size_t size) {
    const int fd = memfd_create(name ? name : "shared", MFD_CLOEXEC);
    if (fd >= 0 && ftruncate(fd, off_t(size)) != 0) { close(fd); return -1; }
    return fd;
}
extern "C" size_t ASharedMemory_getSize(int fd) {
    struct stat info{};
    return fstat(fd, &info) == 0 ? size_t(info.st_size) : 0;
}
// Only ever narrows the protection on Android; the runtime asks for read+write, which a memfd already has.
extern "C" int ASharedMemory_setProt(int, int prot) { return prot == (PROT_READ | PROT_WRITE) ? 0 : -1; }

// ---- AAudio on an SDL3 stream. SDL moves a stream opened on the default device along when that device changes, so the
// disconnect callback is never needed.
struct AAudioStreamBuilder {
    int32_t rate = 48000, channels = 2, direction = AAUDIO_DIRECTION_OUTPUT, format = AAUDIO_FORMAT_PCM_FLOAT;
};
struct AAudioStream {
    SDL_AudioStream* sdl = nullptr;
    int32_t rate = 0, channels = 0, burst = 0, capacity = 0;
    int64_t written = 0;
    mutable int64_t read = 0;
    int32_t state = AAUDIO_STREAM_STATE_OPEN;
    mutable std::mutex lock;
    int frameBytes() const { return channels * int(sizeof(float)); }
    int64_t framesRead() const { // (lock held) monotonic, never past written
        const int queued = SDL_GetAudioStreamQueued(sdl);
        if (queued >= 0) read = std::max(read, written - queued / frameBytes());
        return read;
    }
};
extern "C" {
aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder** builder) {
    if (!builder) return AAUDIO_ERROR_NULL;
    *builder = new (std::nothrow) AAudioStreamBuilder;
    return *builder ? AAUDIO_OK : AAUDIO_ERROR_INTERNAL;
}
void AAudioStreamBuilder_setDirection(AAudioStreamBuilder* b, aaudio_direction_t v) { b->direction = v; }
void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder* b, int32_t v) { b->rate = v; }
void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder* b, int32_t v) { b->channels = v; }
void AAudioStreamBuilder_setFormat(AAudioStreamBuilder* b, aaudio_format_t v) { b->format = v; }
void AAudioStreamBuilder_setSharingMode(AAudioStreamBuilder*, aaudio_sharing_mode_t) {}
void AAudioStreamBuilder_setPerformanceMode(AAudioStreamBuilder*, aaudio_performance_mode_t) {}
void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder*, AAudioStream_errorCallback, void*) {}
aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder* b, AAudioStream** out) {
    if (!b || !out) return AAUDIO_ERROR_NULL;
    *out = nullptr;
    if (b->direction != AAUDIO_DIRECTION_OUTPUT || b->format != AAUDIO_FORMAT_PCM_FLOAT || b->rate <= 0 || b->channels <= 0)
        return AAUDIO_ERROR_INVALID_FORMAT;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return AAUDIO_ERROR_UNAVAILABLE;
    const SDL_AudioSpec spec{SDL_AUDIO_F32, b->channels, b->rate};
    SDL_AudioStream* sdl = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr); // opens paused
    if (!sdl) {
        __android_log_print(ANDROID_LOG_ERROR, "Compat", "audio open failed: %s", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return AAUDIO_ERROR_UNAVAILABLE;
    }
    auto* s = new (std::nothrow) AAudioStream;
    if (!s) { SDL_DestroyAudioStream(sdl); SDL_QuitSubSystem(SDL_INIT_AUDIO); return AAUDIO_ERROR_INTERNAL; }
    SDL_AudioSpec device{};
    int deviceFrames = 0;
    if (!SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(sdl), &device, &deviceFrames) || deviceFrames <= 0 || device.freq <= 0) {
        deviceFrames = 1024;
        device.freq = b->rate;
    }
    s->sdl = sdl; s->rate = b->rate; s->channels = b->channels;
    s->burst = std::clamp(int32_t(int64_t(deviceFrames) * b->rate / device.freq), 64, 4096);
    s->capacity = std::max(s->burst * 2, 2048); // two device periods at least, about 43 ms otherwise
    *out = s;
    return AAUDIO_OK;
}
aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder* b) { delete b; return AAUDIO_OK; }
aaudio_result_t AAudioStream_close(AAudioStream* s) {
    if (!s) return AAUDIO_ERROR_NULL;
    SDL_DestroyAudioStream(s->sdl);
    delete s;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return AAUDIO_OK;
}
aaudio_result_t AAudioStream_requestStart(AAudioStream* s) {
    std::lock_guard guard(s->lock);
    if (!SDL_ResumeAudioStreamDevice(s->sdl)) return AAUDIO_ERROR_INVALID_STATE;
    s->state = AAUDIO_STREAM_STATE_STARTED;
    return AAUDIO_OK;
}
aaudio_stream_state_t AAudioStream_getState(AAudioStream* s) { std::lock_guard guard(s->lock); return s->state; }
// Accepts what fits into the capacity and returns that count: the caller paces itself by it (its timeout is always 0).
aaudio_result_t AAudioStream_write(AAudioStream* s, const void* data, int32_t frames, int64_t) {
    if (!data || frames < 0) return AAUDIO_ERROR_ILLEGAL_ARGUMENT;
    std::lock_guard guard(s->lock);
    const int64_t room = s->capacity - (s->written - s->framesRead());
    const int32_t take = int32_t(std::clamp<int64_t>(room, 0, frames));
    if (take && !SDL_PutAudioStreamData(s->sdl, data, take * s->frameBytes())) return AAUDIO_ERROR_INTERNAL;
    s->written += take;
    return take;
}
int64_t AAudioStream_getFramesWritten(AAudioStream* s) { std::lock_guard guard(s->lock); return s->written; }
int64_t AAudioStream_getFramesRead(AAudioStream* s) { std::lock_guard guard(s->lock); return s->framesRead(); }
int32_t AAudioStream_getSampleRate(AAudioStream* s) { return s->rate; }
int32_t AAudioStream_getChannelCount(AAudioStream* s) { return s->channels; }
int32_t AAudioStream_getBufferCapacityInFrames(AAudioStream* s) { return s->capacity; }
int32_t AAudioStream_getFramesPerBurst(AAudioStream* s) { return s->burst; }
int32_t AAudioStream_getDeviceId(AAudioStream* s) { return int32_t(SDL_GetAudioStreamDevice(s->sdl)); }
aaudio_format_t AAudioStream_getFormat(AAudioStream*) { return AAUDIO_FORMAT_PCM_FLOAT; }
aaudio_direction_t AAudioStream_getDirection(AAudioStream*) { return AAUDIO_DIRECTION_OUTPUT; }
}

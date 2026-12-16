// SPDX-License-Identifier: GPL-3.0-or-later
// Linux replacement for the part of AAudio the runtime uses, on an SDL3 audio stream.
#pragma once
#include <cstdint>
typedef int32_t aaudio_result_t;
typedef int32_t aaudio_direction_t;
typedef int32_t aaudio_format_t;
typedef int32_t aaudio_sharing_mode_t;
typedef int32_t aaudio_performance_mode_t;
typedef int32_t aaudio_stream_state_t;
enum { AAUDIO_OK = 0, AAUDIO_ERROR_DISCONNECTED = -899, AAUDIO_ERROR_ILLEGAL_ARGUMENT = -898, AAUDIO_ERROR_INTERNAL = -896,
    AAUDIO_ERROR_INVALID_STATE = -895, AAUDIO_ERROR_NULL = -886, AAUDIO_ERROR_OUT_OF_RANGE = -882,
    AAUDIO_ERROR_UNAVAILABLE = -889, AAUDIO_ERROR_INVALID_FORMAT = -883 };
enum { AAUDIO_DIRECTION_OUTPUT = 0, AAUDIO_DIRECTION_INPUT = 1 };
enum { AAUDIO_FORMAT_INVALID = -1, AAUDIO_FORMAT_UNSPECIFIED = 0, AAUDIO_FORMAT_PCM_I16 = 1, AAUDIO_FORMAT_PCM_FLOAT = 2 };
enum { AAUDIO_SHARING_MODE_EXCLUSIVE = 0, AAUDIO_SHARING_MODE_SHARED = 1 };
enum { AAUDIO_PERFORMANCE_MODE_NONE = 10, AAUDIO_PERFORMANCE_MODE_POWER_SAVING, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY };
enum { AAUDIO_STREAM_STATE_UNINITIALIZED = 0, AAUDIO_STREAM_STATE_UNKNOWN, AAUDIO_STREAM_STATE_OPEN,
    AAUDIO_STREAM_STATE_STARTING, AAUDIO_STREAM_STATE_STARTED, AAUDIO_STREAM_STATE_PAUSING, AAUDIO_STREAM_STATE_PAUSED,
    AAUDIO_STREAM_STATE_FLUSHING, AAUDIO_STREAM_STATE_FLUSHED, AAUDIO_STREAM_STATE_STOPPING, AAUDIO_STREAM_STATE_STOPPED,
    AAUDIO_STREAM_STATE_CLOSING, AAUDIO_STREAM_STATE_CLOSED, AAUDIO_STREAM_STATE_DISCONNECTED };
struct AAudioStream;
struct AAudioStreamBuilder;
typedef void (*AAudioStream_errorCallback)(AAudioStream*, void* user, aaudio_result_t error);
extern "C" {
aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder** builder);
void AAudioStreamBuilder_setDirection(AAudioStreamBuilder*, aaudio_direction_t);
void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder*, int32_t);
void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder*, int32_t);
void AAudioStreamBuilder_setFormat(AAudioStreamBuilder*, aaudio_format_t);
void AAudioStreamBuilder_setSharingMode(AAudioStreamBuilder*, aaudio_sharing_mode_t);
void AAudioStreamBuilder_setPerformanceMode(AAudioStreamBuilder*, aaudio_performance_mode_t);
void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder*, AAudioStream_errorCallback, void* user);
aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder*, AAudioStream**);
aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder*);
aaudio_result_t AAudioStream_close(AAudioStream*);
aaudio_result_t AAudioStream_requestStart(AAudioStream*);
aaudio_stream_state_t AAudioStream_getState(AAudioStream*);
aaudio_result_t AAudioStream_write(AAudioStream*, const void* data, int32_t frames, int64_t timeoutNanoseconds);
int64_t AAudioStream_getFramesWritten(AAudioStream*);
int64_t AAudioStream_getFramesRead(AAudioStream*);
int32_t AAudioStream_getSampleRate(AAudioStream*);
int32_t AAudioStream_getChannelCount(AAudioStream*);
int32_t AAudioStream_getBufferCapacityInFrames(AAudioStream*);
int32_t AAudioStream_getFramesPerBurst(AAudioStream*);
int32_t AAudioStream_getDeviceId(AAudioStream*);
aaudio_format_t AAudioStream_getFormat(AAudioStream*);
aaudio_direction_t AAudioStream_getDirection(AAudioStream*);
}

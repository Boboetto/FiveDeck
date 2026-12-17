// SPDX-License-Identifier: GPL-3.0-or-later
// libfivepocket_vk.so: offered to the game library as its Vulkan loader (recomp_vk_loader_v1). It is linked to
// libvulkan.so.1, so dlsym on its handle finds every Vulkan function there, except the ones below: they present the
// Android window-surface extension the runtime asks for and make an SDL3 window's surface instead.
#include "straighten.h"
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>
#include <android/log.h>
#include <android/native_window.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <dlfcn.h>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#define EXPORT extern "C" __attribute__((visibility("default")))
namespace {
void* driver() {
    static void* handle = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    return handle;
}
template <class F> F real(const char* name) { return driver() ? reinterpret_cast<F>(dlsym(driver(), name)) : nullptr; }
std::mutex lock;
std::unordered_map<VkSurfaceKHR, ANativeWindow*> windows;
constexpr char AndroidSurface[] = VK_KHR_ANDROID_SURFACE_EXTENSION_NAME;
}

EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkEnumerateInstanceExtensionProperties(const char* layer, uint32_t* count, VkExtensionProperties* out) {
    static const auto next = real<PFN_vkEnumerateInstanceExtensionProperties>("vkEnumerateInstanceExtensionProperties");
    if (!next) return VK_ERROR_INITIALIZATION_FAILED;
    if (layer) return next(layer, count, out);
    uint32_t n = 0;
    VkResult r = next(nullptr, &n, nullptr);
    if (r != VK_SUCCESS) return r;
    std::vector<VkExtensionProperties> all(n);
    r = next(nullptr, &n, all.data());
    if (r < 0) return r;
    all.resize(n);
    VkExtensionProperties android{};
    std::strcpy(android.extensionName, AndroidSurface);
    android.specVersion = VK_KHR_ANDROID_SURFACE_SPEC_VERSION;
    all.push_back(android);
    if (!out) { *count = uint32_t(all.size()); return VK_SUCCESS; }
    const uint32_t take = *count < all.size() ? *count : uint32_t(all.size());
    std::memcpy(out, all.data(), take * sizeof *out);
    *count = take;
    return take < all.size() ? VK_INCOMPLETE : VK_SUCCESS;
}

EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkCreateInstance(const VkInstanceCreateInfo* info, const VkAllocationCallbacks* a, VkInstance* out) {
    static const auto next = real<PFN_vkCreateInstance>("vkCreateInstance");
    if (!next) return VK_ERROR_INITIALIZATION_FAILED;
    std::vector<const char*> names;
    bool surface = false;
    const auto add = [&](const char* name) {
        for (const char* have : names) if (!std::strcmp(have, name)) return;
        names.push_back(name);
    };
    for (uint32_t i = 0; i < info->enabledExtensionCount; ++i)
        if (!std::strcmp(info->ppEnabledExtensionNames[i], AndroidSurface)) surface = true;
        else add(info->ppEnabledExtensionNames[i]);
    if (surface) {
        Uint32 n = 0;
        const char* const* wanted = SDL_Vulkan_GetInstanceExtensions(&n); // (needs the video subsystem and a Vulkan window)
        if (!wanted) {
            __android_log_print(ANDROID_LOG_ERROR, "Compat", "SDL names no Vulkan surface extension: %s", SDL_GetError());
            return VK_ERROR_EXTENSION_NOT_PRESENT;
        }
        for (Uint32 i = 0; i < n; ++i) add(wanted[i]);
    }
    VkInstanceCreateInfo own = *info;
    own.enabledExtensionCount = uint32_t(names.size());
    own.ppEnabledExtensionNames = names.data();
    return next(&own, a, out);
}

static VKAPI_ATTR VkResult VKAPI_CALL createSurface(VkInstance instance, const VkAndroidSurfaceCreateInfoKHR* info,
        const VkAllocationCallbacks* a, VkSurfaceKHR* out) {
    auto* window = info->window;
    if (!window || !window->sdl) return VK_ERROR_NATIVE_WINDOW_IN_USE_KHR;
    if (!SDL_Vulkan_CreateSurface(window->sdl, instance, a, out)) {
        __android_log_print(ANDROID_LOG_ERROR, "Compat", "surface: %s", SDL_GetError());
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    std::lock_guard guard(lock);
    windows[*out] = window;
    return VK_SUCCESS;
}
static VKAPI_ATTR void VKAPI_CALL destroySurface(VkInstance instance, VkSurfaceKHR surface, const VkAllocationCallbacks* a) {
    static const auto next = real<PFN_vkDestroySurfaceKHR>("vkDestroySurfaceKHR");
    { std::lock_guard guard(lock); windows.erase(surface); }
    if (next) next(instance, surface, a);
}
// On Wayland a surface has no size of its own (0xFFFFFFFF); Android's always has the window's, and the runtime uses it.
static VKAPI_ATTR VkResult VKAPI_CALL surfaceCapabilities(VkPhysicalDevice device, VkSurfaceKHR surface, VkSurfaceCapabilitiesKHR* out) {
    static const auto next = real<PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR>("vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    if (!next) return VK_ERROR_INITIALIZATION_FAILED;
    const VkResult r = next(device, surface, out);
    if (r == VK_SUCCESS && out->currentExtent.width == UINT32_MAX) {
        std::lock_guard guard(lock);
        const auto at = windows.find(surface);
        out->currentExtent = at == windows.end() ? VkExtent2D{0, 0} :
            VkExtent2D{uint32_t(at->second->width.load()), uint32_t(at->second->height.load())};
    }
    return r;
}

// The shaders with a state machine in them go to the driver as plain nested branches (straighten.h). FIVEDECK_STRAIGHTEN=0: as they are.
#ifndef FIVEDECK_DRAW_TRACE
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkCreateShaderModule(VkDevice device, const VkShaderModuleCreateInfo* info, const VkAllocationCallbacks* a, VkShaderModule* out) {
    static const auto next = real<PFN_vkCreateShaderModule>("vkCreateShaderModule");
    static const bool on = [] { const char* v = std::getenv("FIVEDECK_STRAIGHTEN"); return !v || std::strcmp(v, "0"); }();
    if (!next) return VK_ERROR_INITIALIZATION_FAILED;
    if (on) try {
        if (const auto words = fivedeck::straighten(info->pCode, info->codeSize / 4); !words.empty()) { VkShaderModuleCreateInfo own = *info; own.pCode = words.data(); own.codeSize = words.size() * 4; return next(device, &own, a, out); }
    } catch (...) {}
    return next(device, info, a, out);
}
EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice device, const char* name) {
    static const auto next = real<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr");
    return !std::strcmp(name, "vkCreateShaderModule") ? reinterpret_cast<PFN_vkVoidFunction>(vkCreateShaderModule) : !std::strcmp(name, "vkGetDeviceProcAddr") ? reinterpret_cast<PFN_vkVoidFunction>(vkGetDeviceProcAddr) : next ? next(device, name) : nullptr;
}
#endif
EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char* name) {
    static const auto next = real<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
#define OWN(text, function) if (!std::strcmp(name, text)) return reinterpret_cast<PFN_vkVoidFunction>(function)
    OWN("vkGetInstanceProcAddr", vkGetInstanceProcAddr);
    OWN("vkCreateInstance", vkCreateInstance);
#ifndef FIVEDECK_DRAW_TRACE
    OWN("vkCreateShaderModule", vkCreateShaderModule);
    OWN("vkGetDeviceProcAddr", vkGetDeviceProcAddr);
#endif
    OWN("vkEnumerateInstanceExtensionProperties", vkEnumerateInstanceExtensionProperties);
    OWN("vkCreateAndroidSurfaceKHR", createSurface);
    OWN("vkDestroySurfaceKHR", destroySurface);
    OWN("vkGetPhysicalDeviceSurfaceCapabilitiesKHR", surfaceCapabilities);
#undef OWN
    return next ? next(instance, name) : nullptr;
}

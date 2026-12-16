// SPDX-License-Identifier: GPL-3.0-or-later
// The same calls the game library makes, in its order and through the same entry points: loader table by dlsym on the
// offered handle, the Android surface extension, device 0, a FIFO swapchain of currentExtent, AAudio without blocking.
#include <aaudio/AAudio.h>
#include <android/native_window.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "SELFTEST FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
#define VK(x) do { const VkResult r_ = (x); if (r_ != VK_SUCCESS) { std::fprintf(stderr, "SELFTEST FAIL line %d: %s = %d\n", __LINE__, #x, int(r_)); return 1; } } while (0)

int runSelfTest(ANativeWindow& window, void* vulkan, double seconds) {
    const auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(vulkan, "vkGetInstanceProcAddr"));
    const auto createInstance = reinterpret_cast<PFN_vkCreateInstance>(dlsym(vulkan, "vkCreateInstance"));
    const auto extensions = reinterpret_cast<PFN_vkEnumerateInstanceExtensionProperties>(dlsym(vulkan, "vkEnumerateInstanceExtensionProperties"));
    CHECK(gipa && createInstance && extensions);
    CHECK(dlsym(vulkan, "vkCmdDrawIndexed") && dlsym(vulkan, "vkQueueSubmit")); // found in libvulkan.so.1 behind the shim
    uint32_t n = 0;
    VK(extensions(nullptr, &n, nullptr));
    std::vector<VkExtensionProperties> all(n);
    VK(extensions(nullptr, &n, all.data()));
    bool offered = false;
    for (const auto& e : all) offered |= !std::strcmp(e.extensionName, "VK_KHR_android_surface");
    CHECK(offered);

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_2;
    const char* instanceNames[] = {"VK_KHR_surface", "VK_KHR_android_surface"};
    VkInstanceCreateInfo ii{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ii.pApplicationInfo = &app; ii.enabledExtensionCount = 2; ii.ppEnabledExtensionNames = instanceNames;
    VkInstance instance;
    VK(createInstance(&ii, nullptr, &instance));
#define I(name) const auto name = reinterpret_cast<PFN_##name>(gipa(instance, #name)); CHECK(name)
    I(vkEnumeratePhysicalDevices); I(vkGetPhysicalDeviceProperties); I(vkGetPhysicalDeviceQueueFamilyProperties); I(vkCreateDevice);
    I(vkGetDeviceProcAddr); I(vkCreateAndroidSurfaceKHR); I(vkDestroySurfaceKHR); I(vkGetPhysicalDeviceSurfaceSupportKHR);
    I(vkGetPhysicalDeviceSurfaceCapabilitiesKHR); I(vkGetPhysicalDeviceSurfaceFormatsKHR); I(vkDestroyInstance);
    VK(vkEnumeratePhysicalDevices(instance, &n, nullptr));
    CHECK(n);
    std::vector<VkPhysicalDevice> devices(n);
    VK(vkEnumeratePhysicalDevices(instance, &n, devices.data()));
    const VkPhysicalDevice physical = devices[0]; // as the runtime: device zero
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(physical, &properties);
    std::fprintf(stderr, "SELFTEST device 0: %s\n", properties.deviceName);

    VkAndroidSurfaceCreateInfoKHR si{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    si.window = &window;
    VkSurfaceKHR surface;
    VK(vkCreateAndroidSurfaceKHR(instance, &si, nullptr, &surface));
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &n, nullptr);
    std::vector<VkQueueFamilyProperties> families(n);
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &n, families.data());
    uint32_t family = UINT32_MAX;
    for (uint32_t i = 0; i < n && family == UINT32_MAX; ++i) {
        VkBool32 can = VK_FALSE;
        if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && vkGetPhysicalDeviceSurfaceSupportKHR(physical, i, surface, &can) == VK_SUCCESS && can) family = i;
    }
    CHECK(family != UINT32_MAX);
    VkSurfaceCapabilitiesKHR caps;
    VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps));
    std::fprintf(stderr, "SELFTEST surface %ux%u images %u-%u alpha=%x usage=%x transform=%x\n", caps.currentExtent.width, caps.currentExtent.height,
        caps.minImageCount, caps.maxImageCount, caps.supportedCompositeAlpha, caps.supportedUsageFlags, caps.currentTransform);
    CHECK(caps.currentExtent.width && caps.currentExtent.width != UINT32_MAX);
    uint32_t fn = 0;
    VK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &fn, nullptr));
    std::vector<VkSurfaceFormatKHR> formats(fn);
    VK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &fn, formats.data()));
    VkSurfaceFormatKHR format = formats.at(0);
    for (const auto& f : formats) if (f.format == VK_FORMAT_R8G8B8A8_UNORM) { format = f; break; }

    const float priority = 1;
    VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qi.queueFamilyIndex = family; qi.queueCount = 1; qi.pQueuePriorities = &priority;
    const char* deviceNames[] = {"VK_KHR_swapchain"};
    VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    di.queueCreateInfoCount = 1; di.pQueueCreateInfos = &qi; di.enabledExtensionCount = 1; di.ppEnabledExtensionNames = deviceNames;
    VkDevice device;
    VK(vkCreateDevice(physical, &di, nullptr, &device));
#define D(name) const auto name = reinterpret_cast<PFN_##name>(vkGetDeviceProcAddr(device, #name)); CHECK(name)
    D(vkGetDeviceQueue); D(vkCreateSwapchainKHR); D(vkGetSwapchainImagesKHR); D(vkAcquireNextImageKHR); D(vkQueuePresentKHR); D(vkCreateCommandPool);
    D(vkAllocateCommandBuffers); D(vkBeginCommandBuffer); D(vkEndCommandBuffer); D(vkCmdPipelineBarrier); D(vkCmdClearColorImage); D(vkQueueSubmit);
    D(vkCreateSemaphore); D(vkCreateFence); D(vkWaitForFences); D(vkResetFences); D(vkDeviceWaitIdle); D(vkDestroySwapchainKHR); D(vkDestroyDevice);
    D(vkDestroyCommandPool); D(vkDestroySemaphore); D(vkDestroyFence);
    VkQueue queue;
    vkGetDeviceQueue(device, family, 0, &queue);
    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = surface; ci.minImageCount = std::max(3u, caps.minImageCount); ci.imageFormat = format.format; ci.imageColorSpace = format.colorSpace;
    ci.imageExtent = caps.currentExtent; ci.imageArrayLayers = 1; ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    ci.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR; ci.presentMode = VK_PRESENT_MODE_FIFO_KHR; ci.clipped = VK_TRUE;
    ci.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    VkSwapchainKHR swapchain;
    VK(vkCreateSwapchainKHR(device, &ci, nullptr, &swapchain));
    VK(vkGetSwapchainImagesKHR(device, swapchain, &n, nullptr));
    std::vector<VkImage> images(n);
    VK(vkGetSwapchainImagesKHR(device, swapchain, &n, images.data()));
    VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    pi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; pi.queueFamilyIndex = family;
    VkCommandPool pool;
    VK(vkCreateCommandPool(device, &pi, nullptr, &pool));
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = pool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1;
    VkCommandBuffer commands;
    VK(vkAllocateCommandBuffers(device, &ai, &commands));
    const VkSemaphoreCreateInfo semi{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    const VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkSemaphore acquired;
    std::vector<VkSemaphore> done(images.size());
    VkFence fence;
    VK(vkCreateSemaphore(device, &semi, nullptr, &acquired));
    for (auto& s : done) VK(vkCreateSemaphore(device, &semi, nullptr, &s));
    VK(vkCreateFence(device, &fi, nullptr, &fence));

    AAudioStreamBuilder* builder = nullptr;
    AAudioStream* audio = nullptr;
    CHECK(AAudio_createStreamBuilder(&builder) == AAUDIO_OK);
    AAudioStreamBuilder_setSampleRate(builder, 48000);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    const int opened = AAudioStreamBuilder_openStream(builder, &audio);
    AAudioStreamBuilder_delete(builder);
    if (opened == AAUDIO_OK) {
        std::fprintf(stderr, "SELFTEST audio burst=%d capacity=%d\n", AAudioStream_getFramesPerBurst(audio), AAudioStream_getBufferCapacityInFrames(audio));
        CHECK(AAudioStream_requestStart(audio) == AAUDIO_OK);
    } else std::fprintf(stderr, "SELFTEST audio open failed: %d\n", opened);

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    double phase = 0, elapsed = 0;
    unsigned frames = 0, starved = 0;
    double audioFrom = 0;
    int64_t audioBase = -1;
    while ((elapsed = std::chrono::duration<double>(Clock::now() - start).count()) < seconds) {
        uint32_t image = 0;
        const VkResult acquire = vkAcquireNextImageKHR(device, swapchain, 5'000'000'000ull, acquired, VK_NULL_HANDLE, &image);
        CHECK(acquire == VK_SUCCESS || acquire == VK_SUBOPTIMAL_KHR);
        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        VK(vkBeginCommandBuffer(commands, &bi));
        const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; barrier.image = images[image]; barrier.subresourceRange = range;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
        const float t = float(elapsed);
        const VkClearColorValue colour{{0.1f + 0.1f * std::sin(t), 0.25f + 0.2f * std::sin(t * 1.7f), 0.4f, 1.0f}};
        vkCmdClearColorImage(commands, images[image], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &colour, 1, &range);
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; barrier.dstAccessMask = 0;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; barrier.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
        VK(vkEndCommandBuffer(commands));
        const VkPipelineStageFlags stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount = 1; submit.pWaitSemaphores = &acquired; submit.pWaitDstStageMask = &stage;
        submit.commandBufferCount = 1; submit.pCommandBuffers = &commands; submit.signalSemaphoreCount = 1; submit.pSignalSemaphores = &done[image];
        VK(vkQueueSubmit(queue, 1, &submit, fence));
        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount = 1; present.pWaitSemaphores = &done[image]; present.swapchainCount = 1; present.pSwapchains = &swapchain; present.pImageIndices = &image;
        const VkResult shown = vkQueuePresentKHR(queue, &present);
        CHECK(shown == VK_SUCCESS || shown == VK_SUBOPTIMAL_KHR);
        VK(vkWaitForFences(device, 1, &fence, VK_TRUE, 5'000'000'000ull));
        VK(vkResetFences(device, 1, &fence));
        ++frames;
        if (audio && elapsed > 1.0) { // past the start-up: the rate and the empty-queue count are the steady state's
            if (audioBase < 0) { audioBase = AAudioStream_getFramesRead(audio); audioFrom = std::chrono::duration<double>(Clock::now() - start).count(); }
            if (AAudioStream_getFramesRead(audio) == AAudioStream_getFramesWritten(audio)) ++starved;
        }
        for (int packets = 0; audio && packets < 16; ++packets) { // a quiet 330 Hz tone in the runtime's 256-frame packets
            float samples[512];
            for (int i = 0; i < 256; ++i) samples[2 * i] = samples[2 * i + 1] = 0.03f * float(std::sin(phase + i * 2 * 3.14159265358979 * 330 / 48000));
            const int took = AAudioStream_write(audio, samples, 256, 0);
            CHECK(took >= 0);
            phase = std::fmod(phase + took * 2 * 3.14159265358979 * 330 / 48000, 2 * 3.14159265358979);
            if (took < 256) break;
        }
    }
    if (audio) {
        const double rate = double(AAudioStream_getFramesRead(audio) - audioBase) / (std::chrono::duration<double>(Clock::now() - start).count() - audioFrom);
        std::fprintf(stderr, "SELFTEST audio played %.0f frames/s (48000 expected), queue empty %u times\n", rate, starved);
        CHECK(audioBase >= 0 && rate > 47520 && rate < 48480 && starved == 0);
        AAudioStream_close(audio);
    }
    std::fprintf(stderr, "SELFTEST %u pictures in %.1f s = %.1f per second\n", frames, elapsed, frames / elapsed);
    vkDeviceWaitIdle(device);
    vkDestroyFence(device, fence, nullptr);
    vkDestroySemaphore(device, acquired, nullptr);
    for (auto s : done) vkDestroySemaphore(device, s, nullptr);
    vkDestroyCommandPool(device, pool, nullptr);
    vkDestroySwapchainKHR(device, swapchain, nullptr);
    vkDestroyDevice(device, nullptr);
    vkDestroySurfaceKHR(instance, surface, nullptr);
    vkDestroyInstance(instance, nullptr);
    std::fprintf(stderr, "SELFTEST %s\n", opened == AAUDIO_OK ? "PASS" : "FAIL (no audio)");
    return opened == AAUDIO_OK ? 0 : 1;
}

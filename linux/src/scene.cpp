// SPDX-License-Identifier: GPL-3.0-or-later
// --scene SECONDS [SHADE]: the launcher's animated background at 60 pictures a second, with its GPU time.
#include "overlay.h"
#include <android/native_window.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <dlfcn.h>
#include <thread>
#include <vector>
static const unsigned SceneVertex[] = { // (both made by the build from src/scene)
#include "scene_vert.inc"
};
static const unsigned SceneFragment[] = {
#include "scene_frag.inc"
};
static const unsigned OverlayFragment[] = {
#include "overlay_frag.inc"
};

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "SCENE FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
#define VK(x) do { const VkResult r_ = (x); if (r_ < 0) { std::fprintf(stderr, "SCENE FAIL line %d: %s = %d\n", __LINE__, #x, int(r_)); return 1; } } while (0)

int runScene(ANativeWindow& window, void* vulkan, double seconds, float shade, Overlay* overlay) {
    const auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(vulkan, "vkGetInstanceProcAddr"));
    const auto createInstance = reinterpret_cast<PFN_vkCreateInstance>(dlsym(vulkan, "vkCreateInstance"));
    CHECK(gipa && createInstance);
    VkApplicationInfo app{}; app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO; app.apiVersion = VK_API_VERSION_1_1;
    const char* names[] = {"VK_KHR_surface", "VK_KHR_android_surface"};
    VkInstanceCreateInfo ii{}; ii.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; ii.pApplicationInfo = &app; ii.enabledExtensionCount = 2; ii.ppEnabledExtensionNames = names;
    VkInstance instance; VK(createInstance(&ii, nullptr, &instance));
#define I(n) const auto n = reinterpret_cast<PFN_##n>(gipa(instance, #n)); CHECK(n)
    I(vkEnumeratePhysicalDevices); I(vkGetPhysicalDeviceProperties); I(vkCreateDevice); I(vkGetDeviceProcAddr); I(vkCreateAndroidSurfaceKHR); I(vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
    I(vkGetPhysicalDeviceSurfaceSupportKHR); I(vkGetPhysicalDeviceSurfaceFormatsKHR); I(vkDestroySurfaceKHR); I(vkDestroyInstance);
    uint32_t n = 1; VkPhysicalDevice physical; VK(vkEnumeratePhysicalDevices(instance, &n, &physical)); CHECK(n);
    VkPhysicalDeviceProperties properties; vkGetPhysicalDeviceProperties(physical, &properties);
    VkAndroidSurfaceCreateInfoKHR si{}; si.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR; si.window = &window;
    VkSurfaceKHR surface; VK(vkCreateAndroidSurfaceKHR(instance, &si, nullptr, &surface));
    VkBool32 can = VK_FALSE; VK(vkGetPhysicalDeviceSurfaceSupportKHR(physical, 0, surface, &can)); CHECK(can);
    VkSurfaceCapabilitiesKHR caps; VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps)); CHECK(caps.currentExtent.width);
    n = 0; VK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &n, nullptr)); std::vector<VkSurfaceFormatKHR> formats(n); VK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &n, formats.data()));
    VkSurfaceFormatKHR format = formats.at(0);
    for (const auto& f : formats) if ((f.format == VK_FORMAT_R8G8B8A8_UNORM || f.format == VK_FORMAT_B8G8R8A8_UNORM) && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { format = f; break; }
    const float one = 1; VkDeviceQueueCreateInfo qi{}; qi.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO; qi.queueCount = 1; qi.pQueuePriorities = &one;
    const char* extension = "VK_KHR_swapchain"; VkDeviceCreateInfo di{}; di.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO; di.queueCreateInfoCount = 1; di.pQueueCreateInfos = &qi; di.enabledExtensionCount = 1; di.ppEnabledExtensionNames = &extension;
    VkDevice device; VK(vkCreateDevice(physical, &di, nullptr, &device));
#define D(n) const auto n = reinterpret_cast<PFN_##n>(vkGetDeviceProcAddr(device, #n)); CHECK(n)
    D(vkGetDeviceQueue); D(vkCreateSwapchainKHR); D(vkGetSwapchainImagesKHR); D(vkAcquireNextImageKHR); D(vkQueuePresentKHR); D(vkCreateCommandPool); D(vkAllocateCommandBuffers);
    D(vkBeginCommandBuffer); D(vkEndCommandBuffer); D(vkQueueSubmit); D(vkCreateSemaphore); D(vkCreateFence); D(vkWaitForFences); D(vkResetFences); D(vkDeviceWaitIdle); D(vkDestroyDevice);
    D(vkDestroySwapchainKHR); D(vkCreateRenderPass); D(vkCreateImageView); D(vkCreateFramebuffer); D(vkCreateShaderModule); D(vkCreatePipelineLayout); D(vkCreateGraphicsPipelines);
    D(vkCmdBeginRenderPass); D(vkCmdEndRenderPass); D(vkCmdBindPipeline); D(vkCmdPushConstants); D(vkCmdDraw); D(vkCreateQueryPool); D(vkCmdResetQueryPool); D(vkCmdWriteTimestamp); D(vkGetQueryPoolResults);
    D(vkCreateImage); D(vkGetImageMemoryRequirements); D(vkAllocateMemory); D(vkBindImageMemory); D(vkCreateBuffer); D(vkGetBufferMemoryRequirements); D(vkBindBufferMemory); D(vkMapMemory);
    D(vkCreateSampler); D(vkCreateDescriptorSetLayout); D(vkCreateDescriptorPool); D(vkAllocateDescriptorSets); D(vkUpdateDescriptorSets); D(vkCmdBindDescriptorSets); D(vkCmdPipelineBarrier); D(vkCmdCopyBufferToImage);
    I(vkGetPhysicalDeviceMemoryProperties);
    VkQueue queue; vkGetDeviceQueue(device, 0, 0, &queue);
    const VkExtent2D size = caps.currentExtent;
    VkSwapchainCreateInfoKHR ci{}; ci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR; ci.surface = surface; ci.minImageCount = std::max(3u, caps.minImageCount); ci.imageFormat = format.format;
    ci.imageColorSpace = format.colorSpace; ci.imageExtent = size; ci.imageArrayLayers = 1; ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; ci.preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; ci.presentMode = VK_PRESENT_MODE_FIFO_KHR; ci.clipped = VK_TRUE;
    VkSwapchainKHR swapchain; VK(vkCreateSwapchainKHR(device, &ci, nullptr, &swapchain));
    n = 0; VK(vkGetSwapchainImagesKHR(device, swapchain, &n, nullptr)); std::vector<VkImage> images(n); VK(vkGetSwapchainImagesKHR(device, swapchain, &n, images.data()));
    VkAttachmentDescription at{}; at.format = format.format; at.samples = VK_SAMPLE_COUNT_1_BIT; at.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; at.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    at.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; at.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; at.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ar{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}; VkSubpassDescription sub{}; sub.colorAttachmentCount = 1; sub.pColorAttachments = &ar;
    VkSubpassDependency dep{}; dep.srcSubpass = VK_SUBPASS_EXTERNAL; dep.srcStageMask = dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo ri{}; ri.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO; ri.attachmentCount = 1; ri.pAttachments = &at; ri.subpassCount = 1; ri.pSubpasses = &sub; ri.dependencyCount = 1; ri.pDependencies = &dep;
    VkRenderPass pass; VK(vkCreateRenderPass(device, &ri, nullptr, &pass));
    std::vector<VkFramebuffer> targets(images.size());
    for (std::size_t i = 0; i < images.size(); ++i) {
        VkImageViewCreateInfo vi{}; vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO; vi.image = images[i]; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = format.format; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkImageView view; VK(vkCreateImageView(device, &vi, nullptr, &view));
        VkFramebufferCreateInfo fi{}; fi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO; fi.renderPass = pass; fi.attachmentCount = 1; fi.pAttachments = &view; fi.width = size.width; fi.height = size.height; fi.layers = 1;
        VK(vkCreateFramebuffer(device, &fi, nullptr, &targets[i]));
    }
    struct Push { float width, height, time, shade, night = 0, day = 0; } push{float(size.width), float(size.height), 0, shade};
    const VkPushConstantRange range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push};
    VkPipelineLayoutCreateInfo li{}; li.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO; li.pushConstantRangeCount = 1; li.pPushConstantRanges = &range;
    VkPipelineLayout layout; VK(vkCreatePipelineLayout(device, &li, nullptr, &layout));
    VkPipelineShaderStageCreateInfo stages[2]{};
    for (int i = 0; i < 2; ++i) {
        VkShaderModuleCreateInfo mi{}; mi.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO; mi.codeSize = i ? sizeof SceneFragment : sizeof SceneVertex; mi.pCode = i ? SceneFragment : SceneVertex;
        stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT; stages[i].pName = "main"; VK(vkCreateShaderModule(device, &mi, nullptr, &stages[i].module));
    }
    VkPipelineVertexInputStateCreateInfo input{}; input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo assembly{}; assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO; assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    const VkViewport viewport{0, 0, push.width, push.height, 0, 1}; const VkRect2D area{{0, 0}, size};
    VkPipelineViewportStateCreateInfo vp{}; vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO; vp.viewportCount = vp.scissorCount = 1; vp.pViewports = &viewport; vp.pScissors = &area;
    VkPipelineRasterizationStateCreateInfo raster{}; raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO; raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo samples{}; samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO; samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState ba{}; ba.colorWriteMask = 15; VkPipelineColorBlendStateCreateInfo blend{}; blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO; blend.attachmentCount = 1; blend.pAttachments = &ba;
    VkGraphicsPipelineCreateInfo gi{}; gi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO; gi.stageCount = 2; gi.pStages = stages; gi.pVertexInputState = &input; gi.pInputAssemblyState = &assembly;
    gi.pViewportState = &vp; gi.pRasterizationState = &raster; gi.pMultisampleState = &samples; gi.pColorBlendState = &blend; gi.layout = layout; gi.renderPass = pass;
    VkPipeline pipeline; VK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gi, nullptr, &pipeline));
    struct OverPush { float bar[4], tint[4], slide = 0, alpha = 1; } over{}; float entered = 0; bool first = true;
    // the text and buttons: one picture the launcher draws, uploaded when it changes and blended over the scene
    VkImage picture{}; VkBuffer staging{}; void* mapped = nullptr; VkDescriptorSet set{}; VkPipelineLayout overlayLayout{}; VkPipeline overlayPipeline{};
    const VkImageSubresourceRange whole{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    if (overlay) {
        VkPhysicalDeviceMemoryProperties memory; vkGetPhysicalDeviceMemoryProperties(physical, &memory);
        const auto allocate = [&](const VkMemoryRequirements& need, VkMemoryPropertyFlags want, VkDeviceMemory* out) {
            for (uint32_t i = 0; i < memory.memoryTypeCount; ++i) if ((need.memoryTypeBits >> i & 1) && (memory.memoryTypes[i].propertyFlags & want) == want) {
                VkMemoryAllocateInfo mi{}; mi.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; mi.allocationSize = need.size; mi.memoryTypeIndex = i; return vkAllocateMemory(device, &mi, nullptr, out); }
            return VK_ERROR_OUT_OF_DEVICE_MEMORY; };
        VkImageCreateInfo im{}; im.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO; im.imageType = VK_IMAGE_TYPE_2D; im.format = VK_FORMAT_R8G8B8A8_UNORM; im.extent = {Overlay::Width, Overlay::Height, 1}; im.mipLevels = im.arrayLayers = 1;
        im.samples = VK_SAMPLE_COUNT_1_BIT; im.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; VK(vkCreateImage(device, &im, nullptr, &picture));
        VkMemoryRequirements need; VkDeviceMemory held; vkGetImageMemoryRequirements(device, picture, &need); VK(allocate(need, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &held)); VK(vkBindImageMemory(device, picture, held, 0));
        VkBufferCreateInfo bu{}; bu.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; bu.size = Overlay::Width * Overlay::Height * 4; bu.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT; VK(vkCreateBuffer(device, &bu, nullptr, &staging));
        vkGetBufferMemoryRequirements(device, staging, &need); VK(allocate(need, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &held)); VK(vkBindBufferMemory(device, staging, held, 0)); VK(vkMapMemory(device, held, 0, VK_WHOLE_SIZE, 0, &mapped));
        VkImageViewCreateInfo vi{}; vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO; vi.image = picture; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = im.format; vi.subresourceRange = whole; VkImageView view; VK(vkCreateImageView(device, &vi, nullptr, &view));
        VkSamplerCreateInfo sa{}; sa.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO; sa.magFilter = sa.minFilter = VK_FILTER_LINEAR; sa.addressModeU = sa.addressModeV = sa.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; VkSampler sampler; VK(vkCreateSampler(device, &sa, nullptr, &sampler));
        const VkDescriptorSetLayoutBinding bind{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}; VkDescriptorSetLayoutCreateInfo dl{}; dl.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO; dl.bindingCount = 1; dl.pBindings = &bind;
        VkDescriptorSetLayout setLayout; VK(vkCreateDescriptorSetLayout(device, &dl, nullptr, &setLayout)); const VkDescriptorPoolSize room{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1};
        VkDescriptorPoolCreateInfo dp{}; dp.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO; dp.maxSets = dp.poolSizeCount = 1; dp.pPoolSizes = &room; VkDescriptorPool sets; VK(vkCreateDescriptorPool(device, &dp, nullptr, &sets));
        VkDescriptorSetAllocateInfo da{}; da.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO; da.descriptorPool = sets; da.descriptorSetCount = 1; da.pSetLayouts = &setLayout; VK(vkAllocateDescriptorSets(device, &da, &set));
        const VkDescriptorImageInfo di2{sampler, view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}; VkWriteDescriptorSet wr{}; wr.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; wr.dstSet = set; wr.descriptorCount = 1; wr.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; wr.pImageInfo = &di2; vkUpdateDescriptorSets(device, 1, &wr, 0, nullptr);
        VkPipelineLayoutCreateInfo ol{}; ol.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO; ol.setLayoutCount = 1; ol.pSetLayouts = &setLayout; const VkPushConstantRange overRange{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof over}; ol.pushConstantRangeCount = 1; ol.pPushConstantRanges = &overRange; VK(vkCreatePipelineLayout(device, &ol, nullptr, &overlayLayout));
        VkShaderModuleCreateInfo mi{}; mi.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO; mi.codeSize = sizeof OverlayFragment; mi.pCode = OverlayFragment; VK(vkCreateShaderModule(device, &mi, nullptr, &stages[1].module));
        ba.blendEnable = VK_TRUE; ba.srcColorBlendFactor = ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; ba.dstColorBlendFactor = ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; // (premultiplied)
        gi.layout = overlayLayout; VK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gi, nullptr, &overlayPipeline));
    }
    VkCommandPoolCreateInfo pi{}; pi.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO; pi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; VkCommandPool pool; VK(vkCreateCommandPool(device, &pi, nullptr, &pool));
    VkCommandBufferAllocateInfo ai{}; ai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO; ai.commandPool = pool; ai.commandBufferCount = 1; VkCommandBuffer commands; VK(vkAllocateCommandBuffers(device, &ai, &commands));
    VkQueryPoolCreateInfo qp{}; qp.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO; qp.queryType = VK_QUERY_TYPE_TIMESTAMP; qp.queryCount = 2; VkQueryPool times; VK(vkCreateQueryPool(device, &qp, nullptr, &times));
    VkSemaphoreCreateInfo se{}; se.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO; VkFenceCreateInfo fe{}; fe.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    VkSemaphore acquired; VK(vkCreateSemaphore(device, &se, nullptr, &acquired)); std::vector<VkSemaphore> done(images.size()); for (auto& s : done) VK(vkCreateSemaphore(device, &se, nullptr, &s));
    VkFence fence; VK(vkCreateFence(device, &fe, nullptr, &fence));
    using Clock = std::chrono::steady_clock; const auto start = Clock::now(); auto next = start; std::vector<double> gpu;
    while ((push.time = std::chrono::duration<float>(Clock::now() - start).count()) < seconds && !(overlay && overlay->finished())) {
        std::this_thread::sleep_until(next); next = std::max(next + std::chrono::microseconds(16667), Clock::now()); // 60 a second is plenty for this picture
        uint32_t image = 0; VK(vkAcquireNextImageKHR(device, swapchain, 5'000'000'000ull, acquired, VK_NULL_HANDLE, &image));
        VkCommandBufferBeginInfo bi{}; bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO; VK(vkBeginCommandBuffer(commands, &bi));
        vkCmdResetQueryPool(commands, times, 0, 2); vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, times, 0);
        if (overlay && overlay->copy(mapped)) {
            VkImageMemoryBarrier b{}; b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER; b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = picture; b.subresourceRange = whole;
            vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
            VkBufferImageCopy area2{}; area2.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; area2.imageExtent = {Overlay::Width, Overlay::Height, 1}; vkCmdCopyBufferToImage(commands, staging, picture, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &area2);
            b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT; b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
        }
        if (overlay) { // everything glides to where the launcher wants it
            bool entrance; const Look look = overlay->look(entrance); if (entrance) entered = push.time;
            push.night += (look.night - push.night) * (first ? 1 : .055f); push.day += (look.day - push.day) * (first ? 1 : .055f);
            const bool jump = first || entrance || over.tint[3] != look.tint[3]; for (int i = 0; i < 4; ++i) { over.bar[i] += (look.bar[i] - over.bar[i]) * (jump ? 1 : .34f); over.tint[i] += (look.tint[i] - over.tint[i]) * (jump ? 1 : .25f); }
            const float left = std::max(0.f, 1 - (push.time - entered) / .32f); over.slide = -.05f * left * left * left; over.alpha = 1 - left * left; first = false;
        }
        VkRenderPassBeginInfo rb{}; rb.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO; rb.renderPass = pass; rb.framebuffer = targets[image]; rb.renderArea = area;
        vkCmdBeginRenderPass(commands, &rb, VK_SUBPASS_CONTENTS_INLINE); vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push); vkCmdDraw(commands, 3, 1, 0, 0);
        if (overlay) { vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, overlayPipeline); vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, overlayLayout, 0, 1, &set, 0, nullptr); vkCmdPushConstants(commands, overlayLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof over, &over); vkCmdDraw(commands, 3, 1, 0, 0); }
        vkCmdEndRenderPass(commands);
        vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, times, 1); VK(vkEndCommandBuffer(commands));
        const VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; VkSubmitInfo su{}; su.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO; su.waitSemaphoreCount = su.commandBufferCount = su.signalSemaphoreCount = 1;
        su.pWaitSemaphores = &acquired; su.pWaitDstStageMask = &stage; su.pCommandBuffers = &commands; su.pSignalSemaphores = &done[image]; VK(vkQueueSubmit(queue, 1, &su, fence));
        VkPresentInfoKHR pr{}; pr.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR; pr.waitSemaphoreCount = pr.swapchainCount = 1; pr.pWaitSemaphores = &done[image]; pr.pSwapchains = &swapchain; pr.pImageIndices = &image; VK(vkQueuePresentKHR(queue, &pr));
        VK(vkWaitForFences(device, 1, &fence, VK_TRUE, 5'000'000'000ull)); VK(vkResetFences(device, 1, &fence));
        uint64_t t[2]{}; if (vkGetQueryPoolResults(device, times, 0, 2, sizeof t, t, 8, VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) gpu.push_back(double(t[1] - t[0]) * properties.limits.timestampPeriod / 1e6);
    }
    vkDeviceWaitIdle(device); CHECK(!gpu.empty()); std::sort(gpu.begin(), gpu.end());
    std::fprintf(stderr, "SCENE %ux%u %.1f pictures/s, GPU %.2f ms typical, %.2f ms slowest 1%%\n", size.width, size.height, double(gpu.size()) / push.time, gpu[gpu.size() / 2], gpu[gpu.size() * 99 / 100]);
    vkDestroySwapchainKHR(device, swapchain, nullptr); vkDestroyDevice(device, nullptr); vkDestroySurfaceKHR(instance, surface, nullptr); vkDestroyInstance(instance, nullptr); // (the device takes its objects with it at exit)
    return 0;
}

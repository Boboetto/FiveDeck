// SPDX-License-Identifier: GPL-3.0-or-later
// A developer's build of the shim (libfivepocket_vk_trace.so): measures every draw of one command buffer, about twice a second, and prints
// the costly ones. Per draw times need TU_DEBUG=sysmem (no tiles). Never shipped.
#define FIVEDECK_DRAW_TRACE
#include "vulkan_shim.cpp"
#include <chrono>
#include <cstdio>
namespace {
using Clock = std::chrono::steady_clock;
struct Pipe { uint32_t vs = 0, fs = 0; bool blend = false, zwrite = false, ztest = false; uint32_t samples = 1, cull = 0, topology = 0; };
struct Draw { VkPipeline pipe; uint32_t count, instances; bool indexed; VkRect2D area; bool query; };
std::mutex t; std::unordered_map<VkShaderModule, uint32_t> words; std::unordered_map<VkPipeline, Pipe> pipes;
VkDevice device{}; VkQueryPool pool{}; VkCommandBuffer taken{}; std::vector<Draw> draws; VkPipeline bound{}; VkRect2D scissor{}; bool ended = false, inQuery = false; Clock::time_point at = Clock::now();
constexpr uint32_t Most = 3000;
template <class F> F dev(const char* n) { static const auto g = real<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr"); return reinterpret_cast<F>(g(device, n)); }
void report() {
    static const auto get = dev<PFN_vkGetQueryPoolResults>("vkGetQueryPoolResults"); std::vector<uint64_t> v(draws.size() * 2);
    if (!draws.empty() && get(device, pool, 0, uint32_t(v.size()), v.size() * 8, v.data(), 8, VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) {
        double all = 0; for (std::size_t i = 0; i < draws.size(); ++i) all += double(v[2 * i + 1] - v[2 * i]) / 19200.0; // 19.2 MHz
        if (all > 12) { std::fprintf(stderr, "DRAWS n=%zu ms=%.1f\n", draws.size(), all);
            for (std::size_t i = 0; i < draws.size(); ++i) if (const double ms = double(v[2 * i + 1] - v[2 * i]) / 19200.0; ms > 1.5) { const Draw& d = draws[i]; const Pipe& p = pipes[d.pipe];
                std::fprintf(stderr, "DRAW i=%zu ms=%.1f vs=%u fs=%u blend=%d ztest=%d zwrite=%d samples=%u cull=%u top=%u count=%u inst=%u indexed=%d area=%d,%d %ux%u query=%d\n", i, ms, p.vs, p.fs, p.blend, p.ztest, p.zwrite, p.samples, p.cull, p.topology, d.count, d.instances, d.indexed, d.area.offset.x, d.area.offset.y, d.area.extent.width, d.area.extent.height, d.query); } }
    }
    draws.clear(); taken = {}; at = Clock::now();
}
template <class F> void timed(VkCommandBuffer c, uint32_t n, uint32_t inst, bool indexed, F draw) {
    static const auto stamp = dev<PFN_vkCmdWriteTimestamp>("vkCmdWriteTimestamp"); std::unique_lock g(t); const bool on = c == taken && !ended && draws.size() < Most;
    if (!on) { g.unlock(); draw(); return; }
    const uint32_t i = uint32_t(draws.size()) * 2; stamp(c, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, i); draw(); stamp(c, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pool, i + 1); draws.push_back({bound, n, inst, indexed, scissor, inQuery});
}
}
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkCreateDevice(VkPhysicalDevice p, const VkDeviceCreateInfo* i, const VkAllocationCallbacks* a, VkDevice* o) { const VkResult r = real<PFN_vkCreateDevice>("vkCreateDevice")(p, i, a, o); if (!r) { std::lock_guard g(t); device = *o; VkQueryPoolCreateInfo q{}; q.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO; q.queryType = VK_QUERY_TYPE_TIMESTAMP; q.queryCount = Most * 2; dev<PFN_vkCreateQueryPool>("vkCreateQueryPool")(device, &q, nullptr, &pool); std::fprintf(stderr, "DRAW TRACE on\n"); } return r; }
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkCreateShaderModule(VkDevice d, const VkShaderModuleCreateInfo* i, const VkAllocationCallbacks* a, VkShaderModule* o) { static const auto next = dev<PFN_vkCreateShaderModule>("vkCreateShaderModule"); const VkResult r = next(d, i, a, o); if (!r) { std::lock_guard g(t); words[*o] = uint32_t(i->codeSize / 4); } return r; }
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkCreateGraphicsPipelines(VkDevice d, VkPipelineCache c, uint32_t n, const VkGraphicsPipelineCreateInfo* i, const VkAllocationCallbacks* a, VkPipeline* o) {
    static const auto next = dev<PFN_vkCreateGraphicsPipelines>("vkCreateGraphicsPipelines"); const VkResult r = next(d, c, n, i, a, o);
    if (r >= 0) { std::lock_guard g(t); for (uint32_t k = 0; k < n; ++k) { Pipe p; for (uint32_t s = 0; s < i[k].stageCount; ++s) (i[k].pStages[s].stage == VK_SHADER_STAGE_VERTEX_BIT ? p.vs : p.fs) = words[i[k].pStages[s].module];
        if (auto* b = i[k].pColorBlendState; b && b->attachmentCount) p.blend = b->pAttachments[0].blendEnable; if (auto* z = i[k].pDepthStencilState) p.zwrite = z->depthWriteEnable, p.ztest = z->depthTestEnable; if (auto* m = i[k].pMultisampleState) p.samples = m->rasterizationSamples;
        if (auto* q = i[k].pRasterizationState) p.cull = q->cullMode; if (auto* q = i[k].pInputAssemblyState) p.topology = q->topology; pipes[o[k]] = p; } } return r; }
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkBeginCommandBuffer(VkCommandBuffer c, const VkCommandBufferBeginInfo* i) {
    static const auto next = dev<PFN_vkBeginCommandBuffer>("vkBeginCommandBuffer"); static const auto reset = dev<PFN_vkCmdResetQueryPool>("vkCmdResetQueryPool"); const VkResult r = next(c, i); std::lock_guard g(t); const auto age = Clock::now() - at;
    if (taken && ended && age > std::chrono::milliseconds(1200)) report();
    if (!taken && age > std::chrono::milliseconds(100)) { reset(c, pool, 0, Most * 2); taken = c; ended = false; at = Clock::now(); } return r; }
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkEndCommandBuffer(VkCommandBuffer c) { static const auto next = dev<PFN_vkEndCommandBuffer>("vkEndCommandBuffer"); { std::lock_guard g(t); if (c == taken && !ended) { ended = true; if (draws.size() < 100) { draws.clear(); taken = {}; at = Clock::now() - std::chrono::milliseconds(95); } } } return next(c); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdBindPipeline(VkCommandBuffer c, VkPipelineBindPoint b, VkPipeline p) { static const auto next = dev<PFN_vkCmdBindPipeline>("vkCmdBindPipeline"); if (c == taken && b == VK_PIPELINE_BIND_POINT_GRAPHICS) bound = p; next(c, b, p); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdSetScissor(VkCommandBuffer c, uint32_t f, uint32_t n, const VkRect2D* r) { static const auto next = dev<PFN_vkCmdSetScissor>("vkCmdSetScissor"); if (c == taken) scissor = *r; next(c, f, n, r); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdBeginQuery(VkCommandBuffer c, VkQueryPool p, uint32_t q, VkQueryControlFlags f) { static const auto next = dev<PFN_vkCmdBeginQuery>("vkCmdBeginQuery"); if (c == taken) inQuery = true; next(c, p, q, f); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdEndQuery(VkCommandBuffer c, VkQueryPool p, uint32_t q) { static const auto next = dev<PFN_vkCmdEndQuery>("vkCmdEndQuery"); if (c == taken) inQuery = false; next(c, p, q); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdDraw(VkCommandBuffer c, uint32_t n, uint32_t i, uint32_t f, uint32_t fi) { static const auto next = dev<PFN_vkCmdDraw>("vkCmdDraw"); timed(c, n, i, false, [&] { next(c, n, i, f, fi); }); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdDrawIndexed(VkCommandBuffer c, uint32_t n, uint32_t i, uint32_t f, int32_t v, uint32_t fi) { static const auto next = dev<PFN_vkCmdDrawIndexed>("vkCmdDrawIndexed"); timed(c, n, i, true, [&] { next(c, n, i, f, v, fi); }); }
EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice d, const char* n) {
    for (const char* own : {"vkCreateShaderModule", "vkCreateGraphicsPipelines", "vkBeginCommandBuffer", "vkEndCommandBuffer", "vkCmdBindPipeline", "vkCmdSetScissor", "vkCmdBeginQuery", "vkCmdEndQuery", "vkCmdDraw", "vkCmdDrawIndexed", "vkGetDeviceProcAddr"})
        if (!std::strcmp(own, n)) { static void* self = [] { Dl_info i{}; dladdr(reinterpret_cast<void*>(&vkCmdDrawIndexed), &i); return dlopen(i.dli_fname, RTLD_NOW | RTLD_NOLOAD); }(); return reinterpret_cast<PFN_vkVoidFunction>(dlsym(self, n)); }
    return real<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr")(d, n); }

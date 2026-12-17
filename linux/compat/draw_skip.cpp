// SPDX-License-Identifier: GPL-3.0-or-later
// A developer's build of the shim (libfivepocket_vk_skip.so): leaves out the draws of chosen shaders while the game runs, to find which one
// paints something. /tmp/fd-skip holds pixel shader numbers ("0000abcd"); a change is taken at once. "list" in it prints the draws of a frame
// (/tmp/fd-draws). Every shader goes to /tmp/fd-mod. Never shipped.
#define FIVEDECK_DRAW_TRACE
#include "vulkan_shim.cpp"
#include <chrono>
#include <cstdio>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
namespace {
using Clock = std::chrono::steady_clock;
struct Pipe { uint32_t vs = 0, fs = 0, topology = 0, cull = 0; bool blend = false, ztest = false, zwrite = false, stencil = false, bounds = false; uint32_t mask = 0, format = 0; VkStencilOpState front{}; };
std::mutex t; std::unordered_map<VkShaderModule, uint32_t> names; std::unordered_map<VkPipeline, Pipe> pipes; std::unordered_map<VkCommandBuffer, VkPipeline> bound;
std::set<uint32_t> skip; float biasC = 1, biasS = 1; std::set<std::pair<float, float>> biases; bool listing = false; std::FILE* out = nullptr; timespec seen{}; Clock::time_point at{}; VkDevice device{};
template <class F> F dev(const char* n) { static const auto g = real<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr"); return reinterpret_cast<F>(g(device, n)); }
void poll() { // under the lock, once a frame
    if (out) { std::fclose(out); out = nullptr; std::rename("/tmp/fd-draws.new", "/tmp/fd-draws"); }
    biasC = biasS = 1; if (std::FILE* f = std::fopen("/tmp/fd-bias", "r")) { if (std::fscanf(f, "%f %f", &biasC, &biasS) != 2) biasC = biasS = 1; std::fclose(f); }
    struct stat s{}; if (stat("/tmp/fd-skip", &s)) { skip.clear(); seen = {}; return; }
    if (s.st_mtim.tv_sec == seen.tv_sec && s.st_mtim.tv_nsec == seen.tv_nsec) return;
    seen = s.st_mtim; skip.clear(); char w[64];
    if (std::FILE* f = std::fopen("/tmp/fd-skip", "r")) { while (std::fscanf(f, "%63s", w) == 1) if (!std::strcmp(w, "list")) out = std::fopen("/tmp/fd-draws.new", "w"); else skip.insert(uint32_t(std::strtoul(w, nullptr, 16))); std::fclose(f); }
}
bool want(VkCommandBuffer c, uint32_t n, bool indexed) {
    std::lock_guard g(t); const Pipe& p = pipes[bound[c]];
    if (out) std::fprintf(out, "fs=%08x vs=%08x n=%u indexed=%d top=%u cull=%u blend=%d z=%d%d stencil=%d cmp=%u ref=%u/%u/%u bounds=%d mask=%x fmt=%u\n", p.fs, p.vs, n, indexed, p.topology, p.cull, p.blend, p.ztest, p.zwrite, p.stencil, p.front.compareOp, p.front.reference, p.front.compareMask, p.front.writeMask, p.bounds, p.mask, p.format);
    return !skip.count(p.fs) && !(p.vs && skip.count(p.vs));
}
}
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkCreateDevice(VkPhysicalDevice p, const VkDeviceCreateInfo* i, const VkAllocationCallbacks* a, VkDevice* o) { const VkResult r = real<PFN_vkCreateDevice>("vkCreateDevice")(p, i, a, o); if (!r) { std::lock_guard g(t); device = *o; mkdir("/tmp/fd-mod", 0755); } return r; }
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkCreateShaderModule(VkDevice d, const VkShaderModuleCreateInfo* i, const VkAllocationCallbacks* a, VkShaderModule* o) {
    static const auto next = dev<PFN_vkCreateShaderModule>("vkCreateShaderModule"); VkShaderModuleCreateInfo own = *i; const auto easy = fivedeck::straighten(i->pCode, i->codeSize / 4); if (!easy.empty()) own.pCode = easy.data(), own.codeSize = easy.size() * 4; const VkResult r = next(d, &own, a, o);
    if (!r) { uint32_t h = 2166136261u; for (std::size_t k = 0; k < i->codeSize / 4; ++k) h = (h ^ i->pCode[k]) * 16777619u; char n[64]; std::snprintf(n, sizeof n, "/tmp/fd-mod/%08x.spv", h);
        if (access(n, F_OK)) if (std::FILE* f = std::fopen(n, "wb")) { std::fwrite(i->pCode, 1, i->codeSize, f); std::fclose(f); } std::lock_guard g(t); names[*o] = h; } return r; }
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkCreateGraphicsPipelines(VkDevice d, VkPipelineCache c, uint32_t n, const VkGraphicsPipelineCreateInfo* i, const VkAllocationCallbacks* a, VkPipeline* o) {
    static const auto next = dev<PFN_vkCreateGraphicsPipelines>("vkCreateGraphicsPipelines"); const VkResult r = next(d, c, n, i, a, o);
    if (r >= 0) { std::lock_guard g(t); for (uint32_t k = 0; k < n; ++k) { Pipe p; for (uint32_t s = 0; s < i[k].stageCount; ++s) (i[k].pStages[s].stage == VK_SHADER_STAGE_VERTEX_BIT ? p.vs : p.fs) = names[i[k].pStages[s].module];
        if (auto* b = i[k].pColorBlendState; b && b->attachmentCount) p.blend = b->pAttachments[0].blendEnable, p.mask = b->pAttachments[0].colorWriteMask;
        if (auto* z = i[k].pDepthStencilState) p.zwrite = z->depthWriteEnable, p.ztest = z->depthTestEnable, p.stencil = z->stencilTestEnable, p.bounds = z->depthBoundsTestEnable, p.front = z->front;
        for (auto* q = static_cast<const VkBaseInStructure*>(i[k].pNext); q; q = q->pNext) if (q->sType == VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO) { auto* x = reinterpret_cast<const VkPipelineRenderingCreateInfo*>(q); if (x->colorAttachmentCount) p.format = x->pColorAttachmentFormats[0]; }
        if (auto* q = i[k].pRasterizationState) p.cull = q->cullMode; if (auto* q = i[k].pInputAssemblyState) p.topology = q->topology; pipes[o[k]] = p; } } return r; }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdBindPipeline(VkCommandBuffer c, VkPipelineBindPoint b, VkPipeline p) { static const auto next = dev<PFN_vkCmdBindPipeline>("vkCmdBindPipeline"); if (b == VK_PIPELINE_BIND_POINT_GRAPHICS) { std::lock_guard g(t); bound[c] = p; } next(c, b, p); }
EXPORT VKAPI_ATTR VkResult VKAPI_CALL vkQueuePresentKHR(VkQueue q, const VkPresentInfoKHR* i) { static const auto next = dev<PFN_vkQueuePresentKHR>("vkQueuePresentKHR"); { std::lock_guard g(t); poll(); } return next(q, i); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdSetDepthBias(VkCommandBuffer c, float k, float m, float s) { static const auto next = dev<PFN_vkCmdSetDepthBias>("vkCmdSetDepthBias"); { std::lock_guard g(t); if (biases.insert({k, s}).second && biases.size() < 60) std::fprintf(stderr, "BIAS constant=%g clamp=%g slope=%g after fs=%08x\n", k, m, s, pipes[bound[c]].fs); k *= biasC; s *= biasS; } next(c, k, m, s); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdDraw(VkCommandBuffer c, uint32_t n, uint32_t i, uint32_t f, uint32_t fi) { static const auto next = dev<PFN_vkCmdDraw>("vkCmdDraw"); if (want(c, n, false)) next(c, n, i, f, fi); }
EXPORT VKAPI_ATTR void VKAPI_CALL vkCmdDrawIndexed(VkCommandBuffer c, uint32_t n, uint32_t i, uint32_t f, int32_t v, uint32_t fi) { static const auto next = dev<PFN_vkCmdDrawIndexed>("vkCmdDrawIndexed"); if (want(c, n, true)) next(c, n, i, f, v, fi); }
EXPORT VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetDeviceProcAddr(VkDevice d, const char* n) {
    for (const char* own : {"vkCreateShaderModule", "vkCreateGraphicsPipelines", "vkCmdBindPipeline", "vkQueuePresentKHR", "vkCmdSetDepthBias", "vkCmdDraw", "vkCmdDrawIndexed", "vkGetDeviceProcAddr"})
        if (!std::strcmp(own, n)) { static void* self = [] { Dl_info i{}; dladdr(reinterpret_cast<void*>(&vkCmdDrawIndexed), &i); return dlopen(i.dli_fname, RTLD_NOW | RTLD_NOLOAD); }(); return reinterpret_cast<PFN_vkVoidFunction>(dlsym(self, n)); }
    return real<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr")(d, n); }

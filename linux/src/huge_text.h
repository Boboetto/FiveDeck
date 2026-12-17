// SPDX-License-Identifier: GPL-3.0-or-later
// The translated game is about 300 MB of machine code that runs a little everywhere. In 4 KB pages the processor spends much of its time
// looking addresses up, so the code is moved to anonymous memory in 2 MB pages, at the same addresses.
#pragma once
#include <elf.h>
#include <link.h>
#include <sys/mman.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace fivedeck {
// Call it right after dlopen, before any thread runs the library's code. On any failure the library stays as it was.
inline bool hugeText(void* library) {
    if (const char* off = std::getenv("FIVEDECK_HUGE_TEXT"); off && *off == '0') return false;
    link_map* map = nullptr;
    if (dlinfo(library, RTLD_DI_LINKMAP, &map) || !map) return false;
    struct Find { ElfW(Addr) base; std::uintptr_t begin = 0, end = 0; } find{map->l_addr};
    dl_iterate_phdr([](dl_phdr_info* i, std::size_t, void* data) {
        auto& f = *static_cast<Find*>(data);
        if (i->dlpi_addr != f.base) return 0;
        for (int k = 0; k < i->dlpi_phnum; ++k)
            if (const auto& p = i->dlpi_phdr[k]; p.p_type == PT_LOAD && (p.p_flags & PF_X) && !(p.p_flags & PF_W) && p.p_memsz > f.end - f.begin) {
                f.begin = i->dlpi_addr + p.p_vaddr; f.end = f.begin + p.p_filesz;
            }
        return 1;
    }, &find);
    constexpr std::uintptr_t Huge = 2u << 20;
    const std::uintptr_t begin = (find.begin + Huge - 1) & ~(Huge - 1), end = find.end & ~(Huge - 1); // whole 2 MB pages only
    if (!find.begin || end <= begin) return false;
    const std::size_t bytes = end - begin;
    void* room = mmap(nullptr, bytes + Huge, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (room == MAP_FAILED) return false;
    auto* copy = reinterpret_cast<char*>((reinterpret_cast<std::uintptr_t>(room) + Huge - 1) & ~(Huge - 1));
    bool ok = !madvise(copy, bytes, MADV_HUGEPAGE);
    if (ok) {
        std::memcpy(copy, reinterpret_cast<const void*>(begin), bytes);
        __builtin___clear_cache(copy, copy + bytes);
        ok = !mprotect(copy, bytes, PROT_READ | PROT_EXEC)
            && mremap(copy, bytes, bytes, MREMAP_MAYMOVE | MREMAP_FIXED, reinterpret_cast<void*>(begin)) == reinterpret_cast<void*>(begin);
    }
    if (ok) __builtin___clear_cache(reinterpret_cast<char*>(begin), reinterpret_cast<char*>(end));
    // What is left of the room: its unaligned ends, or all of it after a failure (the moved part is already gone from here).
    auto* tail = copy + (ok ? bytes : 0); auto* limit = static_cast<char*>(room) + bytes + Huge;
    if (ok) { if (copy > room) munmap(room, std::size_t(copy - static_cast<char*>(room))); if (limit > tail) munmap(tail, std::size_t(limit - tail)); }
    else munmap(room, bytes + Huge);
    std::fprintf(stderr, "game code in 2 MB pages: %s (%zu MB)\n", ok ? "yes" : "no", bytes >> 20);
    return ok;
}
}

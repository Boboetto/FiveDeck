// SPDX-License-Identifier: GPL-3.0-or-later
// Linux replacement for the NDK header of the same name, on memfd.
#pragma once
#include <cstddef>
extern "C" {
int ASharedMemory_create(const char* name, size_t size);
size_t ASharedMemory_getSize(int fd);
int ASharedMemory_setProt(int fd, int prot);
}

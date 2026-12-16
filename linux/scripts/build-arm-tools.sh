#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# In the container: the host programs for ARM64 Linux, so that the console itself can translate the discs. Run build-host-tools.sh first
# (it lays out the sources). The shader translators follow once DXC is built for ARM64.
set -e
W=/work/build/host; A=/work/build/arm-tools; O=/work/arm-tools
mkdir -p "$A" "$O"
for t in xex_image xmem_lzx xex_patch XenonRecomp; do
  cmake -S "$W/src/tools/$t" -B "$A/$t" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_TOOLCHAIN_FILE=/repo/linux/aarch64-linux.cmake \
    "-DCMAKE_CXX_FLAGS=-include cstdlib -include cstdint" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 > "$A/$t.log" 2>&1 || { tail -20 "$A/$t.log"; exit 1; }
  cmake --build "$A/$t" $( [ $t = XenonRecomp ] && echo --target XenonRecomp ) >> "$A/$t.log" 2>&1 || { grep -E 'error' "$A/$t.log" | head; exit 1; }
done
for f in xex_image/xex_image xmem_lzx/xmem-lzx xex_patch/xex_patch; do cp "$A/$f" "$O/"; done
cp "$(find "$A/XenonRecomp" -type f -name XenonRecomp -perm -u+x | head -1)" "$O/"
cp /work/host-tools/ppc_context.h "$O/"; file "$O"/*

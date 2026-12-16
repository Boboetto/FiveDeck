#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# In the container: the glslc and spirv-val that Android NDK r27c was built from (Google's public sources, tag ndk-r27c, in
# /work/shaderc-src), for the PC and for ARM64. The recipe's start-up shaders are compared by hash, so the compiler must be this one.
set -e
S=/work/shaderc-src/shaderc
for k in pc arm; do
  A=/work/build/glslc-$k; t=""; [ $k = arm ] && t="-DCMAKE_TOOLCHAIN_FILE=/repo/linux/aarch64-linux.cmake"
  [ $k = pc ] && t="-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++"
  cmake -S $S -B $A -G Ninja -DCMAKE_BUILD_TYPE=Release $t -DSHADERC_SKIP_TESTS=ON -DSHADERC_SKIP_EXAMPLES=ON -DSHADERC_SKIP_COPYRIGHT_CHECK=ON -DSPIRV_SKIP_TESTS=ON \
    -DSPIRV_WERROR=OFF -DENABLE_GLSLANG_BINARIES=OFF "-DCMAKE_CXX_FLAGS=-w -include cstdint" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 > /work/glslc-$k.log 2>&1 || { tail -20 /work/glslc-$k.log; exit 1; }
  cmake --build $A --target glslc_exe spirv-val -- -j ${JOBS:-3} >> /work/glslc-$k.log 2>&1 || { grep -E 'error|FAILED' /work/glslc-$k.log | head; exit 1; }
done
O=/work/ndk/shader-tools/linux-x86_64; mkdir -p $O /work/arm-tools/shader-tools
cp /work/build/glslc-pc/glslc/glslc $(find /work/build/glslc-pc -type f -name spirv-val) $O/
cp /work/build/glslc-arm/glslc/glslc $(find /work/build/glslc-arm -type f -name spirv-val) /work/arm-tools/shader-tools/
$O/glslc --version

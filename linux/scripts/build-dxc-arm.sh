#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# In the container: Microsoft's DirectX Shader Compiler for ARM64 Linux from its own sources (/work/dxc-src, tag v1.9.2607). Microsoft
# publishes no such build. The two table generators that run during the build come from the official x86-64 release.
set -e
D=$(echo /work/downloads-dxc/dxc/linux_dxc_*/bin); A=/work/build/dxc-arm
git config --global --add safe.directory '*'
cmake -S /work/dxc-src -B $A -G Ninja -C /work/dxc-src/cmake/caches/PredefinedParams.cmake -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/repo/linux/aarch64-linux.cmake -DCMAKE_CROSSCOMPILING=ON -DLLVM_TABLEGEN=$D/llvm-tblgen -DCLANG_TABLEGEN=$D/clang-tblgen \
  -DLLVM_DEFAULT_TARGET_TRIPLE=aarch64-unknown-linux-gnu -DLLVM_HOST_TRIPLE=aarch64-unknown-linux-gnu -DHLSL_INCLUDE_TESTS=OFF -DSPIRV_BUILD_TESTS=OFF \
  -DLLVM_INCLUDE_TESTS=OFF -DCLANG_INCLUDE_TESTS=OFF -DLLVM_ENABLE_WERROR=OFF -DSPIRV_WERROR=OFF -DCMAKE_CXX_FLAGS="-w -include cstdint" -DCMAKE_C_FLAGS=-w \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5
nice -n 15 cmake --build $A --target dxc dxcompiler -- -j ${JOBS:-3}
file $A/bin/dxc-3.7 $A/lib/libdxcompiler.so

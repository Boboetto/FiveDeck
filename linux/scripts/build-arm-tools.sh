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
# the shader translators and their checker, against DXC as scripts/build-dxc-arm.sh built it
X=$W/xenos; mkdir -p "$O/dxc/bin" "$O/dxc/lib"
cp /work/build/dxc-arm/bin/dxc-3.7 "$O/dxc/bin/"; cp /work/build/dxc-arm/lib/libdxcompiler.so "$O/dxc/lib/"; cp /work/host-tools/dxc/LICEN* "$O/dxc/"
llvm-strip "$O/dxc/bin/dxc-3.7" "$O/dxc/lib/libdxcompiler.so"
for state in base main gradient reglod coissue coissue-reglod; do
  f=$state; t=XenosRecomp; [ $state = base ] && { f=v41; t="XenosRecomp XenosShaderPreflight"; }
  mkdir -p "$X/$state/wrapper-arm" "$O/xenos/$f"
  sed "s|IMPORTED_LOCATION \"[^\"]*\"|IMPORTED_LOCATION \"$O/dxc/lib/libdxcompiler.so\"|" "$X/$state/wrapper/CMakeLists.txt" > "$X/$state/wrapper-arm/CMakeLists.txt"
  cmake -S "$X/$state/wrapper-arm" -B "$A/xenos-$state" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_TOOLCHAIN_FILE=/repo/linux/aarch64-linux.cmake \
    "-DCMAKE_CXX_FLAGS=-include cstdlib -include cstdint -include atomic" -DCMAKE_SKIP_RPATH=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5 > "$A/xenos-$state.log" 2>&1 || { tail -20 "$A/xenos-$state.log"; exit 1; }
  cmake --build "$A/xenos-$state" --target $t >> "$A/xenos-$state.log" 2>&1 || { grep -E 'error' "$A/xenos-$state.log" | head; exit 1; }
  cp "$(find "$A/xenos-$state" -type f -name XenosRecomp | head -1)" "$O/xenos/$f/"; cp "$X/$state/src/XenosRecomp/shader_common.h" "$O/xenos/$f/"
  echo "arm $state ok"
done
mkdir -p "$O/xenos/main"; cp "$(find "$A/xenos-base" -type f -name XenosShaderPreflight | head -1)" "$O/xenos/main/"

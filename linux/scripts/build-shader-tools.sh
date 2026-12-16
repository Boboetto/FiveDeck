#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# In the container: the shader translator in its six states and its checker, for x86-64 Linux, against Microsoft's DXC release.
# The layout is the one tools/own_disc/shader_toolchain.py names (build_host_tools.ps1 does the same on Windows).
set -e
B=/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder/sources/host-programs/xenos
D=/work/downloads-dxc/dxc/linux_dxc_2026_07_29.x86_x64
W=/work/build/host/xenos; O=/work/host-tools
mkdir -p "$W" "$O/dxc/bin" "$O/dxc/lib"
for state in base main gradient reglod coissue coissue-reglod; do
  r="$W/$state"; mkdir -p "$r/wrapper" "$r/src"
  cp -r "$B/base/." "$r/src/"; [ $state = base ] || cp -r "$B/$state/." "$r/src/"
  cat > "$r/wrapper/CMakeLists.txt" <<C
cmake_minimum_required(VERSION 3.20)
project(XenosRecompLinux C CXX)
add_library(Microsoft::DirectXShaderCompiler SHARED IMPORTED GLOBAL)
set_target_properties(Microsoft::DirectXShaderCompiler PROPERTIES IMPORTED_LOCATION "$D/lib/libdxcompiler.so" IMPORTED_NO_SONAME ON
    INTERFACE_INCLUDE_DIRECTORIES "$W/include;$W/include/dxc")
set(XENOS_RECOMP_AIR OFF CACHE BOOL "" FORCE)
set(XENOS_RECOMP_DXIL OFF CACHE BOOL "" FORCE)
add_subdirectory("\${CMAKE_CURRENT_LIST_DIR}/../src" xenos)
C
done
mkdir -p "$W/include/dxc"; cp -r "$D/include/." "$W/include/"; cp -r "$D/include/." "$W/include/dxc/"
for d in "$W/include" "$W/include/dxc"; do cp /work/downloads-dxc/WinAdapter.h "$d/"; done # (same tag; the release leaves it out)
for state in base main gradient reglod coissue coissue-reglod; do
  r="$W/$state"; t=XenosRecomp; [ $state = base ] && t="XenosRecomp XenosShaderPreflight"
  if cmake -S "$r/wrapper" -B "$r/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
      "-DCMAKE_CXX_FLAGS=-include cstdlib -include cstdint -include atomic" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 > "$r/log" 2>&1 \
      && cmake --build "$r/build" --target $t >> "$r/log" 2>&1; then
    f=$state; [ $state = base ] && f=v41
    mkdir -p "$O/xenos/$f"; cp "$(find "$r/build" -type f -name XenosRecomp | head -1)" "$O/xenos/$f/"; cp "$r/src/XenosRecomp/shader_common.h" "$O/xenos/$f/"
    echo "$state ok"
  else echo "$state FAILED"; grep -E 'error|Error' "$r/log" | head -10; fi
done
mkdir -p "$O/xenos/main"; cp "$(find "$W/base/build" -type f -name XenosShaderPreflight | head -1)" "$O/xenos/main/"
cp "$D/bin/dxc-3.7" "$O/dxc/bin/"; cp -P "$D"/lib/libdxcompiler.so* "$D"/lib/libdxil.so* "$O/dxc/lib/"; cp "$D"/LICEN* "$O/dxc/"
find "$O" -type f | sort | xargs ls -la
echo "## try it"
export LD_LIBRARY_PATH=$O/dxc/lib
"$O/dxc/bin/dxc-3.7" --version
for s in generic_depth_word generic_depth_df_resolve; do
  "$O/dxc/bin/dxc-3.7" -spirv -T cs_6_0 -E main -fspv-target-env=vulkan1.1 -O3 /repo/runtime/$s.hlsl -Fo /tmp/$s.spv
  spirv-val --target-env vulkan1.1 /tmp/$s.spv
  echo "$s: valid SPIR-V"
done
for x in v41 main gradient reglod coissue coissue-reglod; do
  [ -x "$O/xenos/$x/XenosRecomp" ] || { echo "translator missing: $x"; exit 1; }
  if ldd "$O/xenos/$x/XenosRecomp" | grep 'not found'; then exit 1; fi
done
echo done

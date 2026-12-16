#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# In the container: builds the builder's host programs that need no DXC, for x86-64 Linux, from the sources in the builder download.
set -e
B=/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder/sources
W=/work/build/host; O=/work/host-tools
mkdir -p "$W/src/tools" "$O"
cp -r "$B/host-programs/tools/." "$W/src/tools/"; cp -r "$B/XenonRecomp" "$W/src/tools/"
# the recipe is written for the generator's calling-wrapper form; its build file turns aliases on for Clang everywhere but on Apple
sed -i 's/    if (NOT APPLE)/    if (FALSE)/' "$W/src/tools/XenonRecomp/XenonRecomp/CMakeLists.txt"
grep -q 'if (FALSE)' "$W/src/tools/XenonRecomp/XenonRecomp/CMakeLists.txt"
conf() { cmake -S "$1" -B "$2" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ "-DCMAKE_CXX_FLAGS=-include cstdlib -include cstdint" -DCMAKE_POLICY_VERSION_MINIMUM=3.5; }
for t in xex_image xmem_lzx xex_patch XenonRecomp; do
  echo "=== $t"
  if conf "$W/src/tools/$t" "$W/$t" > "$W/$t.log" 2>&1 && cmake --build "$W/$t" $( [ $t = XenonRecomp ] && echo --target XenonRecomp ) >> "$W/$t.log" 2>&1; then echo "ok"; else echo "FAILED"; grep -E 'error|Error' "$W/$t.log" | head -12; fi
done
[ -x "$W/xmem_lzx/xmem_lzx_tests" ] && "$W/xmem_lzx/xmem_lzx_tests" && echo "xmem_lzx tests ok"
for f in "$W/xex_image/xex_image" "$W/xmem_lzx/xmem-lzx" "$W/xex_patch/xex_patch"; do [ -x "$f" ] && cp "$f" "$O/"; done
x=$(find "$W/XenonRecomp" -type f -name XenonRecomp -perm -u+x | head -1); [ -n "$x" ] && cp "$x" "$O/"
cp "$B/XenonRecomp/XenonUtils/ppc_context.h" "$O/"
ls -la "$O"
for f in XenonRecomp xex_image xex_patch xmem-lzx; do [ -x "$O/$f" ] || { echo "missing: $f"; exit 1; }; done

#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# In the container: the translator's own tests, per state, on Linux.
W=/work/build/host/xenos; bad=0
for s in base main gradient reglod coissue coissue-reglod; do
  echo "== $s"
  cmake -S $W/$s/wrapper -B $W/$s/build-test -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ "-DCMAKE_CXX_FLAGS=-include cstdlib -include cstdint -include atomic" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 > $W/$s/test.log 2>&1 && cmake --build $W/$s/build-test >> $W/$s/test.log 2>&1 || { echo "build failed"; bad=1; grep -E 'error' $W/$s/test.log | head -5; continue; }
  for t in $(find $W/$s/build-test -type f -name 'XenosShader*Tests' | sort); do if LD_LIBRARY_PATH=/work/host-tools/dxc/lib $t > /tmp/o 2>&1; then echo "ok   $(basename $t)"; else bad=1; echo "FAIL $(basename $t)"; tail -5 /tmp/o; fi; done
done
exit $bad

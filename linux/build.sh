#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Everything that can be built without the discs: the container image, the host tools, the decoder, the launcher; then the tests.
set -e
cd "$(dirname "$(realpath "$0")")"
[ -f work/downloads-dxc/WinAdapter.h ] || { echo "run ./fetch.sh first"; exit 1; }
podman image exists localhost/fivedeck-build || podman build -t localhost/fivedeck-build -f Containerfile .
run() { echo "=== $*"; ./in-container.sh "$@"; }
run sh /repo/linux/scripts/build-host-tools.sh
run sh /repo/linux/scripts/build-shader-tools.sh
run python3 -B /repo/linux/scripts/build-xma.py
run cmake -S /repo/linux -B build/arm64 -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_TOOLCHAIN_FILE=/repo/linux/aarch64-linux.cmake \
    -DBUILDER_DIR=/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder
run cmake --build build/arm64
run sh /repo/linux/tests/test-xenos.sh
run python3 -B /repo/linux/tests/test-translate.py
run python3 -B /repo/linux/tests/try-runtime.py

#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copies the launcher to the console and runs its self-test on the desktop session: deploy-selftest.sh user@host SECONDS
set -e
host=$1; seconds=${2:-6}
cd "$(dirname "$(realpath "$0")")/../work/build/arm64"
ssh "$host" mkdir -p fivepocket-test
scp -q fivepocket-linux libfivepocket_vk.so "$host:fivepocket-test/"
ssh "$host" "cd fivepocket-test && XDG_RUNTIME_DIR=/run/user/\$(id -u) WAYLAND_DISPLAY=wayland-1 SDL_VIDEO_DRIVER=wayland timeout 60 ./fivepocket-linux --selftest $seconds"

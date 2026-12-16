#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs a command in the build container, without network: this repository at /repo (read-only), linux/work at /work.
here=$(dirname "$(realpath "$0")"); mkdir -p "$here/work"
exec podman run --rm --network=none --security-opt label=disable -v "$(dirname "$here")":/repo:ro -v "$here/work":/work -w /work \
    localhost/fivedeck-build "$@"

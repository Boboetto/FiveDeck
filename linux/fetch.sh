#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Downloads what the port builds from into linux/work: the official FivePocket 1.3.0 builder (its sources, recipe and parameter files)
# and Microsoft's DirectX Shader Compiler. Every file is checked by SHA-256. Nothing of the game is fetched: there is nothing to fetch.
set -e
[ "$1" = --accept-dxc-license ] || { echo "Microsoft's DXC has its own licence: https://github.com/microsoft/DirectXShaderCompiler/blob/v1.9.2607/LICENSE.TXT"
  echo "If you accept it: $0 --accept-dxc-license"; exit 2; }
w=$(dirname "$(realpath "$0")")/work; mkdir -p "$w/downloads" "$w/downloads-1.3.0/builder" "$w/downloads-dxc/dxc"; cd "$w/downloads"
get() { # URL SHA256 NAME
  if [ -f "$3" ] && echo "$2  $3" | sha256sum -c --status; then return; fi
  curl -fL --retry 3 -C - -o "$3" "$1"; echo "$2  $3" | sha256sum -c
}
dxc=https://github.com/microsoft/DirectXShaderCompiler
get https://github.com/marcm0de/FivePocket/releases/download/v1.3.0/FivePocket-Builder-1.3.0-windows-x64.zip \
  2911f40fbb01b9f2a2465e891398ea0de665bd9364d33385e3439d81a4b78f8a builder.zip
get $dxc/releases/download/v1.9.2607/linux_dxc_2026_07_29.x86_x64.tar.gz 55665c87824051ed4774ff3280a79ccbbb7d39243b9736ca5e98222134112d54 dxc.tar.gz
get https://raw.githubusercontent.com/microsoft/DirectXShaderCompiler/v1.9.2607/include/dxc/WinAdapter.h \
  f5688a1408a8de8c0c35176bc900f21d7679d492215da94da4ab643cb66867f4 WinAdapter.h
unzip -q -o builder.zip -d ../downloads-1.3.0/builder
tar xzf dxc.tar.gz -C ../downloads-dxc/dxc --no-same-owner
cp WinAdapter.h ../downloads-dxc/
echo "ready"

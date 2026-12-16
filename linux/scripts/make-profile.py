#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""In the container: FivePocket's own disc profile without its two Android-only stages (decoder and library), which FiveDeck builds itself,
and the folder the profile calls the NDK, holding this container's glslc and spirv-val."""
import json, os, shutil
from pathlib import Path
B = Path('/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder/local-analysis/builder/single-screen')
tools = Path('/work/ndk/shader-tools/linux-x86_64'); tools.mkdir(parents=True, exist_ok=True)
for name in ('glslc', 'spirv-val'): shutil.copy(os.path.realpath(shutil.which(name)), tools / name)
p = json.loads((B / 'profile-fivepocket-v1974-3n-ui-next.json').read_text())
gone = {'xma-decoder', 'compile-link'}
p['id'] = 'fivedeck-linux'
p['stages'] = [s for s in p['stages'] if s['id'] not in gone]
p['prerequisites'] = [r for r in p['prerequisites'] if r['id'] != 'ndk-clang']
# the library is FiveDeck's own build, handed in after the other stages (the keys of those do not depend on it)
library = Path('/work/linux-build/libgame.so')
p['stages'].append({'id': 'compile-link', 'adapter': 'supplied', 'source': str(library), 'outputs': {'library': 'linux/libgame.so'}})
p['bundle']['name'] = 'fivedeck.bundle'
p['bundle']['runtime_abi'] = 'fivedeck-linux/1'   # an Android app refuses it: the library is for Linux
for key in ('reference_library_sha256', 'portable_library_sha256', 'build_id', 'compile', 'compiler', 'decoder'):
    p['bundle']['provenance'].pop(key, None)
p['bundle']['provenance']['compile'] = 'FiveDeck, aarch64 Linux'
out = B / 'profile-fivedeck-linux.json'; out.write_text(json.dumps(p, indent=1) + '\n'); print(out)

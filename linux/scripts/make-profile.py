#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""In the container: FivePocket's own disc profile without its two Android-only stages (decoder and library), which FiveDeck builds itself,
which looks for its shader tools in /work/ndk, where build-glslc.sh puts them."""
import json
from pathlib import Path
B = Path('/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder/local-analysis/builder/single-screen')
assert Path('/work/ndk/shader-tools/linux-x86_64/glslc').is_file(), 'run build-glslc.sh first'
p = json.loads((B / 'profile-fivepocket-v1974-3n-ui-next.json').read_text())
gone = {'xma-decoder', 'compile-link'}
p['id'] = 'fivedeck-linux'
p['stages'] = [s for s in p['stages'] if s['id'] not in gone]
# the two stages that depend on the exact glslc go last: everything else is done whatever they say
p['stages'].sort(key=lambda s: s['id'] in ('boot-shaders', 'native-packs'))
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

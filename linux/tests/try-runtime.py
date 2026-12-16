#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""In the container: compiles every runtime unit of the frozen command list for aarch64 Linux (glibc) with the compatibility headers
in place of the NDK's. Units that stop at a header made from the discs are counted apart: they cannot be tried without them."""
import json, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
B = Path('/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder')
S = B / 'local-analysis/builder/single-screen/supplied-v1974-3/runtime-sources'
OUT = Path('/work/build/runtime'); OUT.mkdir(parents=True, exist_ok=True)
m = json.load(open(B / 'local-analysis/builder/single-screen/frozen-v1974-3-manifest.json'))
WORK = '/build/FivePocket/local-analysis/.builder/single-screen/work-cv1974'
def unit(u):
    name = u['name']; src = S / name
    if not src.is_file(): src = B / 'android/app/src/main/cpp' / name
    if not src.is_file(): src = B / 'tools/host_guest_trace' / name
    if not src.is_file(): return name, 'no-source', 'made from the discs'
    args = [a for a in u['command'][1:] if re.match(r'-(D|U|std=|O\d|march|fno-strict|fwrapv|fvis|fPIC|ffp|fno-|ftrap|pthread)', a)
            and not re.match(r'-D(ANDROID|__ANDROID)|-fno-emulated-tls|-fno-canon|-D_FORTIFY|-fno-limit', a)]
    cmd = ['clang++', '--target=aarch64-redhat-linux', '--sysroot=/sysroot', *args, '-D__ANDROID__=1', '-D__ANDROID_API__=26', '-w', '-ferror-limit=8',
           '-I/repo/linux/compat/include', '-iquote', str(S), '-iquote', str(B / 'tools/host_guest_trace'), f'-I{S}', f'-I{B}/tools/host_guest_trace',
           f'-I{B}/android/app/src/main/cpp', f'-I{B}/tools/vulkan_probe', '-I/work/build/xma', '-c', str(src), '-o', str(OUT / (name + '.o'))]
    r = subprocess.run(cmd, capture_output=True, text=True)
    (OUT / (name + '.log')).write_text(' '.join(cmd) + '\n' + r.stderr)
    if r.returncode == 0: return name, 'ok', ''
    miss = re.search(r"fatal error: '([^']+)' file not found", r.stderr)
    errors = [l for l in r.stderr.splitlines() if 'error:' in l]
    return name, 'missing ' + miss[1] if miss else 'error', '\n      '.join(errors[:8])
units = [u for u in m['units'] if u['kind'] == 'runtime']
with ThreadPoolExecutor(4) as pool: results = list(pool.map(unit, units))
for r in results: print(f'{r[0]:42} {r[1]}' + (f'\n      {r[2]}' if r[1] == 'error' else ''))
print(sum(r[1] == 'ok' for r in results), 'of', len(results), 'compile')
sys.exit(any(r[1] == 'error' for r in results))

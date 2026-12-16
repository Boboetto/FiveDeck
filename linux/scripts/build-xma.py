#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""In the container: the XMA decoder (FFmpeg) for aarch64 Linux: the project's plan and steps, another target, no hashes to compare with."""
import json, shutil, subprocess, sys
from pathlib import Path
B = Path('/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder'); T = B / 'tools/own_disc'
sys.dont_write_bytecode = True; sys.path.insert(0, str(T))
import build_xma_decoder as x
plan = json.loads((T / 'xma_decoder/plan.json').read_text())
plan['target'] = 'aarch64-redhat-linux'; plan['identity'] = {}; plan['expect'] = {}
plan['flag_sets'] = [['--sysroot=/sysroot', '-D_POSIX_C_SOURCE=200809', '-D_XOPEN_SOURCE=700', '-D_DEFAULT_SOURCE', *f] for f in plan['flag_sets']]
x.tools = lambda ndk, platform=None: {k: Path(shutil.which(k)) for k in ('clang', 'llvm-ar', 'llvm-ranlib')}
out = Path('/work/build/xma'); shutil.rmtree(out, ignore_errors=True)
report = x.build(plan, B / 'local-analysis/builder/xma-source/ffmpeg-15ece0882e8d.tar', T / 'xma_decoder/configured', None, out, 4)
print(report['units'], 'units,', {k: v['bytes'] for k, v in report['archives'].items()})
# the project's own wmaprodec.c, linked ahead of the library's
cor = out / 'cor02.c'; shutil.copy(T / 'xma_decoder/cor02/libavcodec/wmaprodec.c', cor)
flags = next(plan['flag_sets'][u['flags']] for u in plan['units'] if u['source'] == 'libavcodec/wmaprodec.c')
subprocess.run(['clang', '--target=aarch64-redhat-linux', *flags, '-Ilibavcodec', '-c', 'cor02.c', '-o', 'wmaprodec-linux.o'], cwd=out, check=True)
print('wmaprodec-linux.o ok')

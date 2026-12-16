#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""In the container: a hand-made pixel shader (colour times a constant; nothing of the game) through the builder's own chain."""
import json, os, shutil, struct, subprocess, sys
from pathlib import Path
sys.dont_write_bytecode = True
B = Path('/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder'); H = Path('/work/host-tools')
def be(*v): return struct.pack('>%dI' % len(v), *v)
name = b'gTint\0\0\0'
info = be(28 + 20 + 16) + struct.pack('>HHHHII', 2, 0, 1, 0, 48, 0)[:0]
constant = be(64) + struct.pack('>HHHH', 2, 0, 1, 0) + be(48, 0)          # name at 64, Float4 register 0, type at 48
table = be(28, 64, 0xFFFF0300, 1, 28, 0, 64) + constant + struct.pack('>HHHHHHI', 1, 3, 1, 4, 1, 0, 0) + name
table = be(len(table)) + table
cf0 = (12 << 44) | (2 << 41)                                              # alloc colours
cf1 = 1 | (1 << 12) | (2 << 44)                                           # exec end: one instruction at slot 1
alu = (0x8000 | (0xF << 16) | (50 << 26), 0, (1 << 24) | (1 << 29) | (1 << 31))  # oC0 = r0 * c0
code = be(cf0 & 0xFFFFFFFF, (cf0 >> 32) | ((cf1 & 0xFFFF) << 16), (cf1 >> 16) & 0xFFFFFFFF, *alu)
shader = be(0, len(code), 0, 0, 0, 1 << 5, 0, 1, (10 << 4))               # one interpolator: COLOR0 in r0; output COLOR0
shader_at = 36 + len(table); virtual = shader_at + len(shader)
container = be(0x102A1100, virtual, len(code), 0, 36, 0, shader_at, 0, 0) + table + shader + code
R = Path('/tmp/repo'); out = R / 'local-analysis/t'; shutil.rmtree(out, ignore_errors=True); out.mkdir(parents=True, mode=0o700)
(out / 'synthetic.xenos').write_bytes(container)
env = {'LD_LIBRARY_PATH': str(H / 'dxc/lib'), 'PATH': '/usr/bin'}
bad = 0
for state in ('v41', 'main', 'gradient', 'reglod', 'coissue', 'coissue-reglod'):
    x = H / 'xenos' / state
    r = subprocess.run([x / 'XenosRecomp', out / 'synthetic.xenos', out / f'{state}.hlsl', x / 'shader_common.h'], env=env, capture_output=True, text=True)
    ok = r.returncode == 0 and (out / f'{state}.hlsl').is_file()
    print(f'{state:15} translate', 'ok' if ok else f'FAIL {r.returncode} {r.stdout}{r.stderr}'); bad += not ok
if bad: sys.exit(1)
text = (out / 'main.hlsl').read_text(); print('\n'.join(text[text.rindex('void main') if 'void main' in text else -900:].splitlines()[-14:]))
ndk = Path('/tmp/ndk/shader-tools/linux-x86_64'); ndk.mkdir(parents=True, exist_ok=True)
for t in ('spirv-val', 'glslc'):
    if not (ndk / t).exists(): shutil.copy(os.path.realpath(shutil.which(t)), ndk / t)
sys.path[:0] = [str(B / 'tools/own_disc'), str(B / 'tools/rpf7_inventory')]
import shader_toolchain, importlib
os.chmod(R / 'local-analysis', 0o700)
mod = importlib.import_module("xenos_translate_batch")
report = mod.translate_batch([out / 'synthetic.xenos'], out / 'records', toolchain=mod.Toolchain(**{k: Path(v) for k, v in shader_toolchain.load(None, H, '/tmp/ndk').items()}),
                             repository=R, max_containers=60, constant_binding='descriptor32')
print('builder chain:', report['validated_container_count'], 'validated;', [r.get('status') for r in report['records']])
print(json.dumps(report['records'][0])[:900])
sys.exit(report['validated_container_count'] != 1)

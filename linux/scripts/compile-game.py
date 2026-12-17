#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""In the container: compiles and links the game library for ARM64 Linux from a finished run of the disc stages.

It follows FivePocket's frozen command list (portable_compile.py): the same units, the same inputs checked by SHA-256, the same flags. Only
what belongs to Android changes: the compiler's target and system headers, the NDK's log, audio and shared-memory headers (linux/compat) and
the libraries of the link. A unit is compiled again only when its command or its source changed, so an interrupted run continues.

  compile-game.py --game DIR --output FILE [--jobs N] [--only NAME ...]"""
import argparse, hashlib, json, os, re, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
sys.dont_write_bytecode = True
ap = argparse.ArgumentParser()
ap.add_argument('--game', type=Path, required=True); ap.add_argument('--output', type=Path, required=True)
ap.add_argument('--jobs', type=int, default=os.cpu_count() or 4); ap.add_argument('--only', nargs='*'); ap.add_argument('--chunks', action='store_true', help="only the translated game code: it needs no native shader packs")
ap.add_argument('--builder', type=Path, default=Path('/work/downloads-1.3.0/builder/FivePocket-Builder-1.3.0-windows-x64/builder'))
ap.add_argument('--port', type=Path, default=Path('/repo/linux')); ap.add_argument('--xma', type=Path, default=Path('/work/build/xma'))
ap.add_argument('--compat', type=Path, default=Path('/work/build/arm64/libfivepocket_compat.a')); ap.add_argument('--sysroot', default='/sysroot')
a = ap.parse_args()
B, G = a.builder.resolve(), a.game.resolve()
sys.path.insert(0, str(B / 'tools/own_disc'))
import portable_compile, replay_build, compile_rehearsal  # noqa: E402
S = B / 'local-analysis/builder/single-screen'
FROZEN = 'local-analysis/.builder/single-screen/work-cv1974'
manifest = json.loads((S / 'frozen-v1974-3-manifest.json').read_text())
profile = json.loads((S / 'profile-fivepocket-v1974-3n-ui-next.json').read_text())
out = {s['id']: s['outputs'] for s in profile['stages']}
supplied = S / 'supplied-v1974-3'
later = {'compile/redirect.ld', 'xma/libavcodec/libavcodec.a', 'xma/libavutil/libavutil.a'}
stages = [('stage:recipe', G / 'recipe/chunks'), ('stage:codegen', G / 'codegen/ppc'), ('stage:overrides', G / 'shader-overrides'),
          ('stage:xma', a.xma), ('stage:fixes', G / 'shader-fixes')]
given = [('supplied:cor02', B / 'tools/own_disc/xma_decoder/cor02'), ('supplied:runtime', supplied / 'runtime-sources'),
         ('supplied:exports', supplied / 'private_trace.exports'), ('supplied:context', supplied / 'ppc_context.h')]
if a.chunks: later |= {rel[len(FROZEN) + 1:] for rel in manifest['inputs'] if rel.startswith(FROZEN + '/native-packs/')}
origins = portable_compile.lay_out(manifest, FROZEN, G, stages, given, later)
print(len(origins), 'inputs in place, every one with the expected SHA-256', flush=True)
# FiveDeck's own changes to FivePocket's runtime, made after its files were checked: unit -> (text, its replacement), each found exactly once
EDITS = {'generic_renderer.cpp': [
    # The state of GPU particles (snow, sparks) is gathered from the pictures the GPU wrote. A stream whose components the vertex shader itself
    # reorders (shaderFeed) was refused and read from old memory instead: long triangles across the screen. The shader reorders the gathered
    # values just as it does the fetched ones.
    ('f.expAdjust || at.convert || at.shaderConvert || at.shaderFeed!=0x688 || at.offset || stride[b]!=8)return "fetch-format";',
     'f.expAdjust || at.convert || at.shaderConvert || at.offset || stride[b]!=8)return "fetch-format";')]}
for name, changes in EDITS.items():
    path = next(G.glob('compile/attempts/*/src/' + name)); text = path.read_text()
    for old, new in changes:
        if text.count(old) != 1: sys.exit(f'{name}: the text to change is there {text.count(old)} times')
        text = text.replace(old, new)
    path.unlink(); path.write_text(text)   # (a new file: the checked one may be a link)
tr = replay_build.Translator(manifest, str(B), '/usr', [(FROZEN, str(G))])
TARGET = ['--target=aarch64-redhat-linux', f'--sysroot={a.sysroot}']
ANDROID = re.compile(r'--target=.*|--sysroot=.*|-DANDROID|-Werror.*|-no-canonical-prefixes|-static-libstdc\+\+')
def command(u):
    words = [w for w in tr.command(u['command']) if not ANDROID.fullmatch(w)]
    if u['name'] == 'wmaprodec-android':   # FFmpeg's C: the feature macros it sets itself on Linux
        own = ['-D_POSIX_C_SOURCE=200809', '-D_XOPEN_SOURCE=700', '-D_DEFAULT_SOURCE']
    else:                                  # the runtime's Android side, answered by linux/compat
        own = ['-D__ANDROID__=1', '-D__ANDROID_API__=26', f'-I{a.port}/compat/include']
    return [words[0], *TARGET, *own, *words[1:], '-w']
state_file = G / 'linux-compile.json'
state = json.loads(state_file.read_text()) if state_file.is_file() else {}
units = sorted((u for u in manifest['units'] if (not a.only or u['name'] in a.only) and (not a.chunks or u['kind'] == 'chunk')), key=lambda u: -(u.get('seconds_here') or 0))
cwd = tr.word(manifest['cwd']); os.makedirs(cwd, exist_ok=True)
compat = hashlib.sha256(b''.join(p.read_bytes() for p in sorted((a.port / 'compat/include').rglob('*.h')))).hexdigest()
def build(u):
    words, obj = command(u), Path(tr.word(u['object']))
    key = hashlib.sha256(json.dumps([words, compat, *([EDITS[u['name']]] if u['name'] in EDITS else [])]).encode()).hexdigest()
    if state.get(u['name']) == key and obj.is_file(): return u['name'], key, 0, ''
    obj.parent.mkdir(parents=True, exist_ok=True); t = time.time()
    r = subprocess.run(words, cwd=cwd, capture_output=True, text=True)
    if r.returncode: obj.unlink(missing_ok=True)
    return u['name'], key, time.time() - t, '' if r.returncode == 0 else '\n'.join([l for l in r.stderr.splitlines() if 'error' in l][:8]) or f'exit {r.returncode}: {r.stderr[-500:]}'
bad, spent, t0 = [], 0, time.time()
with ThreadPoolExecutor(a.jobs) as pool:
    for n, done in enumerate(as_completed([pool.submit(build, u) for u in units]), 1):
        name, key, seconds, error = done.result(); spent += seconds
        if error: bad.append(name); print(f'FAILED {name}\n{error}', flush=True)
        else:
            state[name] = key; tmp = state_file.with_suffix('.tmp'); tmp.write_text(json.dumps(state)); tmp.replace(state_file)
        if n % 10 == 0 or n == len(units): print(f'COMPILE {n}/{len(units)} {time.time() - t0:.0f}s', flush=True)
if bad: sys.exit(f'{len(bad)} units failed')
if a.only or a.chunks: sys.exit(0)
objects = sorted(Path(tr.word(next(u['object'] for u in manifest['units'] if u['name'] == 'trace_runner.cpp'))).parent.glob('*.o'))
text, hooked = compile_rehearsal.redirect_script(shutil.which('llvm-nm'), objects)
(G / 'compile/redirect.ld').write_text(text)
print('redirect:', text.count('\n'), 'lines,', hooked, 'hooks kept', flush=True)
DROP = ('-llog', '-landroid', '-laaudio', '-lvulkan', '-Wl,--fatal-warnings', '-Qunused-arguments')
words, link = tr.command(manifest['link']['command']), []
it = iter(words[1:])
for w in it:
    if w == '-Xlinker': next(it); continue                      # the dependency file
    if w == '-o': next(it); continue
    if w in DROP or ANDROID.fullmatch(w): continue
    for lib in ('libavcodec/libavcodec.a', 'libavutil/libavutil.a'):
        if w.endswith('/xma/' + lib): w = str(a.xma / lib)
    link.append(w)
a.output.parent.mkdir(parents=True, exist_ok=True); fresh = a.output.with_suffix('.new')
rsp = G / 'linux-link.rsp'; rsp.write_text('\n'.join('"' + w + '"' for w in [*TARGET, '-fuse-ld=lld', *link, str(a.compat), '-lSDL3', '-ldl', '-o', str(fresh)]))
r = subprocess.run(['/usr/bin/clang++', '@' + str(rsp)], cwd=cwd, capture_output=True, text=True)
if r.returncode: sys.exit('LINK FAILED\n' + r.stderr[:6000])
fresh.replace(a.output)
print('LIBRARY', a.output, a.output.stat().st_size, 'bytes', f'{time.time() - t0:.0f}s')

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""On the console: lays out the folder the game library runs from, out of the player's own two disc images. Python's standard library only.

  install-data.py --builder DIR --records DIR --play ISO --install ISO --files DIR [--made DIR ...] [--language WORD]

--records holds FivePocket's two start records (config.json and start-request.bin: names, sizes, SHA-256 values and start arguments).
--made names folders with what the earlier steps made (image, catalogs, start-up shaders, shader pack); files are found by their SHA-256.
Every file gets its name only after its size and SHA-256 were checked, so a run that was stopped continues with the next call.
Progress goes to standard output as "STEP done total name". Exit 0: complete. 3: files are missing (named). 1: an error."""
import argparse, hashlib, json, os, shutil, sys
from pathlib import Path
sys.dont_write_bytecode = True
ap = argparse.ArgumentParser()
for n in ('builder', 'records', 'play', 'install', 'files'): ap.add_argument('--' + n, type=Path, required=True)
ap.add_argument('--made', type=Path, action='append', default=[]); ap.add_argument('--language', default='american')
a = ap.parse_args()
LANGUAGES = 'american french german italian spanish portuguese polish russian korean chinese mexican'.split()
if a.language not in LANGUAGES: ap.error('--language wants one of ' + ', '.join(LANGUAGES))
sys.path[:0] = [str(a.builder / 'tools/own_disc'), str(a.builder / 'tools/host_guest_trace')]
from disc_builder import XisoDisc, disc_copy, BuilderError  # noqa: E402
import stfs_inventory  # noqa: E402
TITLE = 0x545408A7
PLAY = {'08e44da0c420f1c6686ea09faed83d085351cd56b973e1945554012521bcdeea': 'common.rpf', '5c7a633870485a4e79738fa6169e5a7937b39ba4474fb6f51a994c8dc6b8e525': 'xbox360a.rpf',
    'f0ca93fbe6b3dfbf50c026e0d77a71e8294b13a5a775af1b6a64f07b0fc10a3d': 'default.xex', '9d15357ffb79a815020f2bdb66b0faee8ec0873a6499c927569f236bdda41cb1': 'xbox360b.rpf',
    '159902888e5406ce4fff59831a9ecf7b4d0816080f65ddd7789d2038091ffd16': 'common/data/installpartitions.meta', '04f4fd93791723c5205b814290003c86fd23a99910edaeb58a338fff9af3cce9': 'audio_rel.rpf',
    '14558590d94ce5af23b416a79e298d47e335878a3d932639a9f4ff3d9175f7c7': 'sfx/audio_cs.rpf', '9d8b825c57029213340730514f92355f71208c8451fb669e1e4a702bc27e36a3': 'sfx/audio_misc.rpf',
    'c541e611f63a34d71ea409c9882770901161462985c30acebaa828ea15626739': 'sfx/audio_music.rpf', '55e9a283545f813a1ec0896d757c716c524e0261aa72da27ad368c2b0726b8a9': 'sfx/audio_radio.rpf'}
INSTALL = {'ae1c120717f93e397f7561798bc9e8e42ef9fa367e250bf12c774cd86ddb7d88': (0, 'part0.rpf'), '96bc0b2719da62e933476c095a16ad54157f38753da465209c58a3802bfe52bd': (0, 'part0.timestamp'),
    '78c21d9a783186e0ae4a4828d9b72fa27f5f7938177079e73d1f039e4f6dbfd8': (1, 'part1.rpf'), '20b768dd4d6a085fdc8002ebab2467df7f7ac6c6c4b5e16b0fa3337a9e381db1': (1, 'part1.timestamp'),
    'ad9b4679a03508dfeaf729478fb43de867d9f8756f4d4b56e100f20b4af9926e': (2, 'part2.rpf'), 'a27533bb1a9f15d9e273f24cef04b68484da96f9bf9d5e4b0b0ddd6f1989761c': (2, 'part2.timestamp'),
    '1566241deb22e940e0cf7a0408af64f725f9ab82ea008137587f31403bbafb38': (3, 'part3.rpf'), 'ab18d5eaa3bd6d85fd563cabda550f11c5c6b59842ec67336a9b6ecf4fffe874': (3, 'part3.timestamp')}
config = json.loads((a.records / 'config.json').read_text())
files = a.files.absolute(); root = files / 'private-trace'
if files != files.resolve() or len(str(files)) >= 95 or any(not (c.isascii() and (c.isalnum() or c in '_-./')) for c in str(files)):
    sys.exit('the folder must have a plain path without links, shorter than 95 characters: ' + str(files))
run = root / ('run-' + config['startRequest']['runId'])
for d in (files, root, run, files / 'settings'): d.mkdir(parents=True, exist_ok=True); d.chmod(0o700)
for d in config['directories']: (root / d).mkdir(parents=True, exist_ok=True)
def place(item): return run / item['path'] if item['path'] == 'decoded.image.bin' else root / item['path']
wanted = [(place(i), i['size'], i['sha256']) for i in config['data']]
wanted.append((root / config['shaderPack']['name'], config['shaderPack']['size'], config['shaderPack']['sha256']))
seal_file = files / 'settings/verified.json'  # path -> what it was when its hash was checked: a later start need not read 16 GB again
seal = json.loads(seal_file.read_text()) if seal_file.is_file() else {}
def stamp(p): s = p.stat(); return [s.st_size, s.st_mtime_ns, s.st_ino]
def hashed(p):
    with open(p, 'rb') as f: return hashlib.file_digest(f, 'sha256').hexdigest()
def good(p, size, digest):
    if not p.is_file() or p.stat().st_size != size: return False
    if seal.get(str(p)) == [digest, *stamp(p)]: return True
    if hashed(p) != digest: return False
    remember(p, digest); return True
def remember(p, digest):
    seal[str(p)] = [digest, *stamp(p)]; t = seal_file.with_suffix('.tmp'); t.write_text(json.dumps(seal)); t.replace(seal_file)
def finish(part, p, size, digest, got):
    if got != digest or part.stat().st_size != size: part.unlink(); raise BuilderError(f'{p.name}: what was read is not what this release holds (damaged image?)')
    fd = os.open(part, os.O_RDONLY); os.fsync(fd); os.close(fd)
    part.chmod(0o400); part.replace(p); remember(p, digest)
missing = [w for w in wanted if not good(*w)]
total, done = sum(w[1] for w in wanted), sum(w[1] for w in wanted) - sum(w[1] for w in missing)
def say(name): print('STEP', done, total, name, flush=True)
say('checked what is there')
for part in root.rglob('*.part'): part.unlink()
need = sum(w[1] for w in missing) + (2_200_000_000 if any(w[2] in INSTALL for w in missing) else 0) + 500_000_000
if missing and shutil.disk_usage(files).free < need: sys.exit(f'not enough space: {need / 1e9:.1f} GB are needed, {shutil.disk_usage(files).free / 1e9:.1f} GB are free')
made = {}
sizes = {w[1] for w in missing if w[2] not in PLAY and w[2] not in INSTALL}
for base in a.made:
    for p in ([base] if base.is_file() else base.rglob('*')):
        if p.is_file() and p.stat().st_size in sizes: made.setdefault(hashed(p), p)
absent = []
play = XisoDisc(a.play) if any(w[2] in PLAY for w in missing) else None
for p, size, digest in missing:
    if digest in INSTALL: continue
    part = p.with_name(p.name + '.part'); p.parent.mkdir(parents=True, exist_ok=True)
    if digest in PLAY: got, _ = disc_copy(play, PLAY[digest], part)
    elif digest in made: shutil.copyfile(made[digest], part); got = hashed(part)
    else: absent.append(p); continue
    finish(part, p, size, digest, got); done += size; say(PLAY.get(digest, p.name))
packs = {}
for w in missing:
    if w[2] in INSTALL: packs.setdefault(INSTALL[w[2]][0], []).append(w)
if packs:
    disc = XisoDisc(a.install); found = {}
    with open(disc.image, 'rb') as f:
        todo = [('', disc.root_sector, disc.root_size, 0)]
        while todo:
            at, sector, size, depth = todo.pop()
            for name, (start, length, folder) in disc._read_dir(f, sector, size).items():
                if folder and depth < 8: todo.append((at + name + '/', start, length, depth + 1))
                elif name.upper().startswith(f'{TITLE:08X}0000000') and length > 1_000_000_000: found[int(name[-1], 16)] = at + name
    for number, items in sorted(packs.items()):
        if number not in found: raise BuilderError(f'the install disc does not hold content package {number}')
        package = root / f'package-{number}.part'; disc_copy(disc, found[number], package); say(f'package {number} read')
        with stfs_inventory.Package(package, TITLE) as pack:
            for p, size, digest in items:
                entry = next(e for e in pack.entries if not e.directory and e.path.replace('\\', '/').split('/')[-1].lower() == INSTALL[digest][1])
                part = p.with_name(p.name + '.part'); part.unlink(missing_ok=True); got = pack.extract(entry, part); finish(part, p, size, digest, got); done += size; say(INSTALL[digest][1])
        package.unlink()
# the start request with this folder's name in place of the phone's
request = (a.records / 'start-request.bin').read_bytes().replace(config['filesRoot'].encode() + b'/', str(files).encode() + b'/')
target = run / 'arguments.bin'
if not target.is_file() or target.read_bytes() != request:
    t = run / 'arguments.new'; t.write_bytes(request); t.chmod(0o400); t.replace(target)
for name in config['switches']:
    s = root / name
    if not s.exists() and name != 'diag-fps-overlay': s.touch()
# FiveDeck's own choice: lamps and sparks mark their area with the two stencil bits they need and keep the rest. The full mark also wiped the
# bits that say "this is a person", so the last pass over people left out a dark patch with straight edges.
(root / 'diag-force-no-depth-bounds').touch()
(files / 'settings/language.txt').write_text(a.language + '\n')
(files / 'settings/run-id.txt').write_text(config['startRequest']['runId'] + '\n')
if absent: print('MISSING', *[str(p.relative_to(files)) for p in absent], sep='\n  '); sys.exit(3)
print('COMPLETE', files)

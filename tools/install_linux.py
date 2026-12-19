#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Installs or removes the mod. Only adds files; never changes a game file.
  install_linux.py GAME_DIR [--build build] | install_linux.py GAME_DIR --uninstall
--sounds DIR takes the Krypt sounds from another folder, see docs/krypt-sounds.md.
GAME_DIR is the folder that holds MK11.exe (Binaries/Retail)."""
import argparse, hashlib, json, pathlib, shutil, struct, sys

root = pathlib.Path(__file__).resolve().parent.parent
known = {0x6915CC2D: 'MK11.exe', 0x6915CCF1: 'MK11_DX12.exe'}  # link times, as in src/hooks.cpp


def digest(path): return hashlib.sha256(path.read_bytes()).hexdigest()


def link_time(path):
    with path.open('rb') as f:
        f.seek(0x3C); f.seek(struct.unpack('<I', f.read(4))[0] + 8)
        return struct.unpack('<I', f.read(4))[0]


parser = argparse.ArgumentParser()
parser.add_argument('game', type=pathlib.Path)
parser.add_argument('--build', type=pathlib.Path, default=root / 'build')
parser.add_argument('--uninstall', action='store_true')
parser.add_argument('--sounds', type=pathlib.Path, default=root / 'third_party/krypt-sounds')
options = parser.parse_args()
game, mod = options.game, options.game / 'MK11Access'
manifest = mod / 'installed.json'
old = json.loads(manifest.read_text()) if manifest.exists() else {}

if options.uninstall:
    if not old: sys.exit('The mod is not installed here.')
    for name, sha in old.items():
        path = game / name
        if path.exists() and digest(path) == sha: path.unlink()
        elif path.exists(): print('kept, changed since install:', name)
    manifest.unlink()
    (mod / 'krypt.map').unlink(missing_ok=True)  # made by the mod from the game's files
    for folder in (mod / 'wine', mod / 'licenses', mod / 'sounds', mod):  # settings and logs are the player's and stay
        try: folder.rmdir()
        except OSError: print('kept, not empty:', folder.name)
    sys.exit(print('Removed. Clear the Steam launch option too.'))

for name in known.values():
    if not (game / name).exists(): sys.exit(f'{name} is not in that folder.')
    if known.get(link_time(game / name)) != name: sys.exit(f'Unknown version of {name}; not installing.')
prism = root / 'third_party/prism'
files = {
    'dinput8.dll': options.build / 'dinput8.dll',
    'MK11Access/prism.dll': prism / 'bin/prism.dll',
    'MK11Access/prism_orca_bridge.dll': prism / 'bin/prism_orca_bridge.dll',
    'MK11Access/wine/prism_orca_bridge.dll.so': prism / 'wine/prism_orca_bridge.dll.so',
    'MK11Access/mk11-access-proton.sh': root / 'tools/mk11-access-proton.sh',
    'MK11Access/licenses/Prism-LICENSE.txt': prism / 'LICENSE',
    'MK11Access/licenses/Prism-NOTICE.txt': prism / 'NOTICE',
    'MK11Access/phonon.dll': root / 'third_party/steamaudio/bin/phonon.dll',
    'MK11Access/licenses/SteamAudio-LICENSE.txt': root / 'third_party/steamaudio/LICENSE.md',
    'MK11Access/licenses/SteamAudio-THIRDPARTY.txt': root / 'third_party/steamaudio/THIRDPARTY.md',
    'MK11Access/licenses/MinHook-LICENSE.txt': root / 'third_party/minhook/LICENSE.txt',
}
files['MK11Access/licenses/Sounds-NOTICE.txt'] = root / 'third_party/krypt-sounds/NOTICE.txt'
files |= {f'MK11Access/sounds/{path.name}': path for path in sorted(options.sounds.glob('*.wav'))}
for name in files:
    target = game / name
    if target.exists() and old.get(name) != digest(target): sys.exit(f'{name} exists and is not ours; stopping.')
done = {}
for name, source in files.items():
    target = game / name
    target.parent.mkdir(parents=True, exist_ok=True)
    fresh = target.with_name(target.name + '.new')
    shutil.copyfile(source, fresh)
    fresh.replace(target)  # safe while the game runs
    done[name] = digest(target)
for name, sha in old.items():  # what an earlier version of the mod brought
    if name not in done and (game / name).exists() and digest(game / name) == sha: (game / name).unlink()
manifest.write_text(json.dumps(done, indent=1))
print('Installed', len(files), 'files.')

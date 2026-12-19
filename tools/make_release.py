#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""make_release.py VERSION : packs MK11 Access into dist/VERSION (refuses to reuse an old folder).

MK11Access-VERSION.zip             by hand, Windows and Linux; "Copy into game folder" goes next to MK11.exe and MK11_DX12.exe
windows/, proton/, proton.json      for the Accessibility Mod Manager

bin/prism.dll must be the one built with Microsoft's tools (see third_party/PROVENANCE.md): it knows every screen
reader. No settings file is packed: the mod creates it when a setting is changed."""
import json, pathlib, sys, zipfile
root = pathlib.Path(__file__).resolve().parent.parent
prism = texts = root / 'third_party/prism'
version = sys.argv[1]
out = root / 'dist' / version
if 'NvdaCtlr'.encode('utf-16le') not in (prism / 'bin/prism.dll').read_bytes(): sys.exit('bin/prism.dll does not know NVDA: take the one from the workflow')

mod = {
    'dinput8.dll': root / 'build/dinput8.dll',
    'MK11Access/prism.dll': prism / 'bin/prism.dll',
    'MK11Access/licenses/LICENSE.txt': root / 'LICENSE',
    'MK11Access/licenses/LICENSE-EXCEPTION.md': root / 'LICENSE-EXCEPTION.md',
    'MK11Access/licenses/PROVENANCE.md': root / 'third_party/PROVENANCE.md',
    'MK11Access/phonon.dll': root / 'third_party/steamaudio/bin/phonon.dll',
    'MK11Access/licenses/SteamAudio-LICENSE.txt': root / 'third_party/steamaudio/LICENSE.md',
    'MK11Access/licenses/SteamAudio-THIRDPARTY.txt': root / 'third_party/steamaudio/THIRDPARTY.md',
    'MK11Access/licenses/MinHook-LICENSE.txt': root / 'third_party/minhook/LICENSE.txt',
    'MK11Access/licenses/Prism-LICENSE.txt': texts / 'LICENSE',
    'MK11Access/licenses/Prism-NOTICE.txt': texts / 'NOTICE',
}
for path in sorted((texts / 'LICENSES').rglob('*')):
    if path.is_file(): mod[f'MK11Access/licenses/Prism-parts/{path.relative_to(texts / "LICENSES")}'] = path
sounds = sorted((root / 'third_party/krypt-sounds').glob('*.wav'))  # optional, see docs/krypt-sounds.md
if sounds:
    notice = root / 'third_party/krypt-sounds/NOTICE.txt'
    if not notice.exists(): sys.exit('third_party/krypt-sounds has no NOTICE.txt: whose sounds, and by what permission?')
    mod |= {f'MK11Access/sounds/{path.name}': path for path in sounds} | {'MK11Access/licenses/Sounds-NOTICE.txt': notice}
if f'"{version}"' not in (root / 'src/version.h').read_text(): sys.exit('src/version.h names another version')
if version.encode() not in (root / 'build/dinput8.dll').read_bytes(): sys.exit('build/dinput8.dll is not that version: build first')
out.mkdir(parents=True)
bridge = {
    'MK11Access/prism_orca_bridge.dll': prism / 'bin/prism_orca_bridge.dll',
    'MK11Access/wine/prism_orca_bridge.dll.so': prism / 'wine/prism_orca_bridge.dll.so',
}


def content(target, source):  # Windows line ends, for older Notepads
    data = source.read_bytes()
    return data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n') if target.endswith('.txt') else data


name = f'MK11Access-{version}'
by_hand = {'Start Here.txt': root / 'docs/start-here.txt'}
by_hand |= {f'Copy into game folder/{target}': source for target, source in (mod | bridge).items()}
by_hand['Copy into game folder/MK11Access/mk11-access-proton.sh'] = root / 'tools/mk11-access-proton.sh'
with zipfile.ZipFile(out / f'{name}.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    for target, source in by_hand.items(): z.writestr(f'{name}/{target}', content(target, source))

game = 'Binaries/Retail'
managed = mod | {'MK11Access/README.txt': root / 'docs/start-here.txt'}
for system, files in (('windows', managed), ('proton', managed | bridge)):
    for target, source in files.items():
        place = out / system / game / target
        place.parent.mkdir(parents=True, exist_ok=True)
        place.write_bytes(content(target, source))
(out / 'proton.json').write_text(json.dumps({
    'steamAppId': '976310',
    'gameDisplayName': 'Mortal Kombat 11',
    # Open before a Linux manager release: the manager's wrapper refuses any program but this one, so DirectX 12 would not start. See docs/current-state.md.
    'gameExecutable': f'{game}/MK11.exe',
    'launchMode': 'direct',
    'bridgeDirectory': f'{game}/MK11Access/wine',
    'wineDllOverrides': ['dinput8=n,b'],
    'wineDllProxyPaths': {'dinput8': f'{game}/dinput8.dll'},
}, indent=2))
print(out.relative_to(root), len(by_hand), 'files by hand,', len(managed), 'for Windows,', len(managed | bridge), 'for Proton')

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Writes the four lists src/screens.cpp includes.

hidden_clips.inc  clips whose texts cannot be seen until the game plays another label: they rest without them, or
                  begin on a frame called "Off". Clips without texts are listed when they open and close.
own_clips.inc     clips that the movie's own scripts open. The mod sees only labels played by the program, so for
                  these a label proves nothing and they are never taken as hidden.
start_parts.inc   parts that are missing until the clip around them gets a label, as the options of a closed panel.
gone_parts.inc    "movie:clip|label|part": what a clip does not show while it stands on that label, as the last lines of a
                  list on "Cells12". Those parts keep the texts of an earlier list.

usage: hidden_clips.py SCREEN_MAP XML_FOLDER SCRIPT_FOLDER      (screen_map.py output; folders as for label_check.py)
"""
import pathlib
import re
import subprocess
import sys

here = pathlib.Path(__file__).parent


def check(option):
    run = subprocess.run([sys.executable, here / 'label_check.py', sys.argv[2], sys.argv[3], option], capture_output=True, text=True, check=True)
    return set(run.stdout.split())


movies, name = {}, ''
for line in open(sys.argv[1], encoding='utf-8'):
    if line.startswith('## '):
        name = line.split()[1]
        root = re.search(r'root labels: Off@1\b', line)
        movies[name] = ([('_root', 'B')] if root else [], [])
    elif match := re.match(r'  (\w) (\S+)(?: x\d+)?(?: : ([^,\s]+))?', line):
        kind, path, first = match.groups()
        if 'hadow' in path: continue
        if kind == 'T': movies[name][1].append(path)
        elif first == 'Off': movies[name][0].append((path, kind))
own, clips = check('--own'), check('--start')
# Opened by SetTipState, a function the checker does not follow.
own |= {f'ui_c_LoadScreen:{tip}.tipVis' for tip in ('textOnlyTip', 'controllerTip')}
# "Off" and "Flash" of a player's level: the number is there with both.
own |= {f'{name}:{clip}' for name, (found, _) in movies.items() for clip, _ in found if clip.endswith('levelDiamond.playerLevel')}
for name, (found, texts) in movies.items():
    for clip, kind in found:
        if kind == 'B' or any(t.startswith(clip + '.') for t in texts): clips.add(f'{name}:{clip}')
# A billboard expands under the cursor, but who plays that label is not known.
clips = {c for c in clips if c not in own and not c.endswith('billboard#.FocusElement')}
for file, lines in (('hidden_clips.inc', clips), ('own_clips.inc', own), ('start_parts.inc', check('--parts')), ('gone_parts.inc', check('--gone'))):
    with open(here.parent / 'src' / file, 'w', encoding='utf-8') as out:
        out.write('// Made by tools/hidden_clips.py; do not edit. Names only, "#" is a number.\n')
        out.writelines(f'"{line}",\n' for line in sorted(lines))

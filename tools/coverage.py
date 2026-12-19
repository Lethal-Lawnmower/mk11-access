#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Lists, per movie, what the reader does not cover: places that take the cursor but hold no text, and texts that
are neither in such a place nor named in src/screens.cpp.

usage: coverage.py SCREEN_MAP [MOVIE]      (the output of screen_map.py; with MOVIE also the names)
"""
import fnmatch
import pathlib
import re
import sys

movies, name = {}, ''
for line in open(sys.argv[1], encoding='utf-8'):
    if line.startswith('## '):
        name = line.split()[1]; movies[name] = []
    elif match := re.match(r'\s+(\w) (\S+)(?: x\d+)?(?: : (.*))?', line):
        movies[name].append((match[1], match[2], match[3] or ''))
source = (pathlib.Path(__file__).parent.parent / 'src/screens.cpp').read_text()
fields = {}
for movie, body in re.findall(r'\{G::\w+, "([^"]+)", \{(.*?)\}(?:, \d)?(?:, true)?\}', source, re.S):
    fields.setdefault(movie, []).extend(re.findall(r'"([^"]+)"', body))
for movie, field in re.findall(r'\{"(ui_\w+)", "([^"]+)"\}', source + (pathlib.Path(__file__).parent.parent / "src/button_line.cpp").read_text()):
    fields.setdefault(movie, []).append(field)
def rule(field): return re.compile(r'(^|\.)' + re.sub(r'(\\#|\d)+', '[0-9#]+', re.escape(field)) + r'($|\.)')
noise = re.compile(r'hadow|[lL]eftFocus|[rR]ightFocus|Benchmark|ButtonLogs|[gG]amer[tT]ag')
for name, items in movies.items():
    focus = [p for k, p, l in items if re.search(r'(Gain_?|To)Focus|[fF]ocused|InFocus|Selected', l) and not noise.search(p)]
    texts = [p for k, p, l in items if k == 'T' and not noise.search(p)]
    homes = set()
    for p in focus:  # the numbered clip around it, at most two levels up
        q = p
        for _ in range(3):
            if any(t.startswith(q + '.') for t in texts): homes.add(q); break
            if q[-1] == '#' or '.' not in q: break
            q = q.rsplit('.', 1)[0]
    mute = [p for p in focus if not any(p == h or p.startswith(h + '.') for h in homes)]
    rules = [rule(f) for movie in fields if fnmatch.fnmatch(name, movie) for f in fields[movie]]
    loose = [t for t in texts if not any(t.startswith(h + '.') for h in homes) and not any(r.search(t) for r in rules)]
    print(f'{name}: {len(texts)} texts, {len(focus)} cursor places, {len(mute)} without text, {len(loose)} texts not covered')
    if len(sys.argv) > 2 and (sys.argv[2] in (name, 'all')):
        for p in mute: print('    mute ', p)
        for p in loose: print('    loose', p)

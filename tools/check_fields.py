#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Checks that every text field named in src/screens.cpp exists in the game's movies.

usage: check_fields.py SCREEN_MAP      (the output of screen_map.py)
"""
import fnmatch
import pathlib
import re
import sys

fields, movie = {}, ''
for line in open(sys.argv[1], encoding='utf-8'):
    if line.startswith('## '):
        movie = line.split()[1]
    elif match := re.match(r'\s+(\w) (\S+)', line):
        fields.setdefault(movie, []).append((match[1], match[2]))
source = (pathlib.Path(__file__).parent.parent / 'src/screens.cpp').read_text()
groups = re.findall(r'\{G::(\w+), "([^"]+)", \{(.*?)\}(?:, \d)?(?:, true)?\}', source, re.S)
missing = 0
for kind, movie, body in groups:
    for field in re.findall(r'"([^"]+)"', body):
        pattern = re.compile(r'(^|\.)' + re.sub(r'(\\#|\d)+', '[0-9#]+', re.escape(field)) + r'($|\.)')
        places = [m for m in fields if fnmatch.fnmatch(m, movie)]
        if not any(pattern.search(path) for m in places for k, path in fields[m] if k == 'T'):
            missing += 1
            leaf = field.split('.')[-2 if field.split('.')[-1] in ('Text', 'text') and '.' in field else -1]
            close = [p for m in places for k, p in fields[m] if k == 'T' and leaf.split('#')[0] in p][:3]
            print(f'{movie}: {field}  close: {close}')
print(f'{sum(len(re.findall(chr(34), g[2])) // 2 for g in groups)} fields, {missing} not found')

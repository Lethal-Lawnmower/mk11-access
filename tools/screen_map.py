# SPDX-License-Identifier: GPL-3.0-only
"""screen_map.py MOVIE.swf... : condensed map of a movie: clips that can have focus, text fields, clips that open.
Numbers in names become "#", with the count of places."""
import pathlib, re, sys, collections
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import swf_tree
sys.setrecursionlimit(5000)
FOCUS = re.compile(r'focus|select|highlight', re.I)
def walk(path):
    root, spr, txt = swf_tree.load(path); out = []
    def rec(node, prefix, seen):
        for name, c in node[0]:
            p = f'{prefix}.{name}' if prefix else name
            k = spr.get(c); out.append((p, c in txt, [l.split('@')[0] for l in k[1]] if k else []))
            if k and c not in seen: rec(k, p, seen | {c})
    rec(root, '', frozenset()); return root, out
for f in sys.argv[1:]:
    root, items = walk(f); groups = collections.OrderedDict()
    for p, text, labels in items:
        key = re.sub(r'\d+', '#', p); g = groups.setdefault(key, [0, text, labels]); g[0] += 1
    print(f'## {pathlib.Path(f).stem}  root labels: {" ".join(l for l in root[1])[:200]}')
    for p, (n, text, labels) in groups.items():
        kind = 'T' if text else 'F' if any(FOCUS.search(l) for l in labels) else 'B' if any(l.startswith('Build') for l in labels) else 'L' if labels else None
        if not kind or kind == 'L' and len(labels) > 24: continue
        short = [l for l in labels if not re.match(r'(Un)?(Dim|Snap)|Base$', l)][:14]
        print(f'  {kind} {p}' + (f' x{n}' if n > 1 else '') + (' : ' + ','.join(short) if short else ''))

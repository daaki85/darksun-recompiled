#!/usr/bin/env python3
"""The failure table of a pointer test suite: the failing rows of OUT/rows.csv (tests/pointer_suite.py,
tests/pointer_check.py) grouped by the conversion that answered and by the suspected cause, as Markdown.

    python3 tests/pointer_table.py /tmp/pt/suite/rows.csv > table.md

The causes are the test plan's:
  A  the arrow is part of the picture (a second arrow, a leftover, ours missing or the wrong shape)
  B  separate conversions with their own scales (the point given is not the pixel under the hand; a part of
     the window with no conversion, where the point is held)
  C  SDL's logical size switched (an event scaled for another picture)
  D  the pointer moved without the hand (the game's point no longer the last move's)
  E  moves dropped while the map is busy
"""
import collections
import csv
import sys


def causes(r):
    """The suspected cause of a failing row, from its notes (the test plan's letters, and what was seen)."""
    n = r['notes']
    out = []
    if 'map busy' in n:
        out.append('E')
    if 'moved without the hand' in n:
        out.append('D')
    if 'event scaled for' in n:
        out.append('C')
    if 'black bars' in n:
        out.append('B: bars give no point')
    if 'changed outside the arrows' in n:
        out.append('B: point held on new art, its light left on')
    if r['rule3_one'] == 'fail' or ('no arrow' in n and 'black bars' not in n):
        out.append('A: arrow missing or doubled')
    if r['rule2_drawn'] == 'fail' and 'dropped' not in r['answer'] and 'no arrow' not in n:
        out.append('B: arrow drawn off the hand')
    if r['rule1_point'] == 'fail':
        out.append('B: point not under the hand')
    return out or ['?']


def area(case):
    parts = case.split('-')
    return '-'.join(parts[:-1]) if parts[-1][0].isdigit() else case


def main():
    rows = list(csv.DictReader(open(sys.argv[1])))
    total = collections.Counter(area(r['case']) for r in rows)
    fails = [r for r in rows if r['result'] == 'fail']
    groups = collections.defaultdict(list)
    for r in fails:
        conv = (r['answer'] or '?').replace(' dropped', '')
        key = (area(r['case']), conv, '+'.join(causes(r)))
        groups[key].append(r)
    print(f'{len(rows)} samples, {len(fails)} failing\n')
    print('| Area | Samples | Conversion that answered | Cause | Failing | Blocker | Major | Minor | Windows | Example |')
    print('| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |')
    for (ar, conv, cause), rs in sorted(groups.items(), key=lambda g: (g[0][0], -len(g[1]))):
        g = collections.Counter(r['grade'] for r in rs)
        sizes = sorted({r['window'] + (' full' if r['full'] == '1' else '') for r in rs})
        ex = rs[0]
        example = f"{ex['case']}/{ex['shot']} {ex['step']}: {ex['notes']}"
        print(f"| {ar} | {total[ar]} | {conv} | {cause} | {len(rs)} | {g['blocker']} | {g['major']} | {g['minor']} | "
              f"{', '.join(sizes)} | {example} |")
    return 0


if __name__ == '__main__':
    sys.exit(main())

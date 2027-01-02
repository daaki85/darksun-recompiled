"""What no rule can tell about an area stands in tables in the cutter. Maps that a mod adds or changes can bring their own lines: a file hd2d_areas.json
in the game's folder (or the one named with --list). Each line takes the place of the cutter's own line for that area; the file README.md tells what they mean.

{"ds1": {"raise": {"19": [80, 94, 76, 0]}, "walls": {"46": [8, 16]}, "cliffs": [12]}, "ds2": {"slab": {"70": [40, 1, 0]}, "cave": [70]}}"""
import json, os
import cut, heights, sides

NAME = 'hd2d_areas.json'
TABLES = {       # name in the file: (the cutter's own table, how many numbers a line has; None: a plain list of areas)
    'raise': (cut.RAISE, 4), 'slope': (cut.SLOPE, 0), 'ridge': (cut.RIDGE, 1), 'whole': (cut.WHOLE, 4), 'cliffs': (cut.CLIFFS, None),
    'walls': (sides.PAD, 2), 'height': (heights.HH, 1), 'slab': (cut.SOLID, 3), 'cave': (cut.CAVE, None), 'flat': (cut.LIE, 0)}
FOR = {'ds1': ('raise', 'slope', 'ridge', 'whole', 'cliffs', 'walls', 'height', 'flat'), 'ds2': ('slab', 'cave', 'flat')}


def read(path, sequel):
    """Takes the lines for this game into the tables. Says what is wrong with a file in words (ValueError)."""
    try:
        with open(path, encoding='utf-8') as f: d = json.load(f)
    except ValueError as e: raise ValueError(f'{path}: {e}') from None
    def bad(what): raise ValueError(f'{path}: {what}')
    if not isinstance(d, dict) or set(d) - set(FOR): bad('the two parts are called "ds1" and "ds2"')
    mine = 'ds2' if sequel else 'ds1'; done = set(); new = []
    for game in d:
        if not isinstance(d[game], dict): bad(f'{game} must hold named tables')
        for name, lines in d[game].items():
            if name not in FOR[game]: bad(f'{game} has no table "{name}"; it has {", ".join(FOR[game])}')
            table, n = TABLES[name]; number = lambda v: type(v) is int and v >= 0
            if n is None:
                if not isinstance(lines, list) or not all(map(number, lines)): bad(f'{game} "{name}" is a list of area numbers')
                if game == mine: new.append((table, lines)); done |= set(lines)
                continue
            if not isinstance(lines, dict): bad(f'{game} "{name}" needs a line for each area')
            for area, v in lines.items():
                v = v if isinstance(v, list) else [v]
                if not area.isdigit() or not v or not all(map(number, v)) or n and len(v) != n: bad(f'{game} "{name}" {area}: {n or "some"} whole number{"" if n == 1 else "s"} wanted')
                if game == mine: new.append((table, {int(area): v[0] if n == 1 else set(v) if name == 'flat' and sequel else tuple(v)})); done.add(int(area))
    for table, v in new: table.update(v)
    if not sequel:
        for a in cut.SLOPE: cut.RAISE.setdefault(a, 0)       # (mesas are raised ground too)
    return sorted(done)

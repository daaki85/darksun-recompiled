#!/usr/bin/env python3
"""make_areas.py --game FOLDER [--mod-dos FOLDER] --out FOLDER [--jobs N] [--check]

Keeps the areas of the HD-2D view (OUT/ds1_41.hda) in step with the player's files. Dark Sun Recompiled runs it before a game starts with that view turned
on, after the mod's Loader is done with its files. An area is cut when there is no file of it, when the cutter has changed, or when something in the games'
files that it was cut from has: OUT/ds1.json keeps what each area asked of which file, and the sum of it. (The Loader writes the party's clothes into its
copy of SEGOBJEX.GFF all the time, which no area asks for, so the files' dates and sums alone would cut everything again and again.)

--check: cuts nothing; code 3 if something has to be cut. Prints a line for each step, 'NN% | step N of M | ...', as the builder does.
The files it makes hold the game's art: they belong on the player's own computer and nowhere else."""
import os
for v in ('OPENBLAS_NUM_THREADS', 'OMP_NUM_THREADS'): os.environ.setdefault(v, '1')        # (one area, one core)
import argparse, json, struct, sys, time, traceback, zlib
HERE = os.path.dirname(os.path.abspath(__file__))
LIST = os.path.join(HERE, 'hd2d_areas.json')            # (what the cutter cannot tell by itself about the mod's areas)


def cutter():
    """The sum of the cutter's own files."""
    c = 0
    for n in sorted(os.listdir(HERE)):
        if n.endswith(('.py', '.json', '.txt')) and not n.startswith('test_'):
            with open(os.path.join(HERE, n), 'rb') as f: c = zlib.crc32(n.encode() + b'\0' + f.read().replace(b'\r', b''), c)
    return c

def dates(folders):
    """Every GFF there is, its size and its date: the same again, and there is nothing to look at."""
    out = []
    for d in folders:
        for e in sorted(os.scandir(d), key=lambda e: e.name):
            if e.name.upper().endswith('.GFF'): s = e.stat(); out.append([e.name, s.st_size, s.st_mtime_ns])
    return out

def total(g, kinds):
    """The sum of what an area asked of the file G: {kind: [numbers, None for the list of them]}."""
    c = 0
    for kind in sorted(kinds):
        for k in kinds[kind]:
            b = json.dumps(g.ids(kind)).encode() if k is None else g.get(kind, k)
            c = zlib.crc32(f'{kind} {k} {-1 if b is None else len(b)}'.encode() + (b or b''), c)
    return c

def asked(game):
    out = {}
    for name, g in game.asked():
        kinds = {}
        for kind, k in g.asked: kinds.setdefault(kind, []).append(k)
        for v in kinds.values(): v.sort(key=lambda k: -1 if k is None else k)
        if kinds: out[name] = [kinds, total(g, kinds)]
    return out

def same(game, files):
    """Would the area, cut from FILES, come out the same today?"""
    for name, (kinds, was) in files.items():
        if name not in game.names: return False
        g = next((g for n, g in game.asked() if n == name), None) or game._area.setdefault(name, game.open(name))
        if total(g, kinds) != was: return False
    return True

def packed(data):
    """An area's file as the program reads it: HD2Z, how long it is, and zlib's packing of it."""
    return b'HD2Z' + struct.pack('<I', len(data)) + zlib.compress(data, 6)

def whole(path):
    try:
        with open(path, 'rb') as f: return f.read(4) == b'HD2Z'
    except OSError: return False

def one(job):
    game, mod, n, path = job
    try:
        import source, cut, pack, lists
        if source.game is None: source.use(game, mod); mod and lists.read(LIST, source.game.sequel)
        source.afresh(); part = path + '.part'
        try:
            pack.pack(cut.area(n), n, part)
            with open(part, 'rb') as f: data = packed(f.read())
            with open(part, 'wb') as f: f.write(data)
            os.replace(part, path)                      # (never half a file under the real name)
        finally:
            if os.path.exists(part): os.remove(part)
        return n, asked(source.game), None
    except OSError as e: return n, None, e.strerror or str(e)
    except Exception: return n, None, traceback.format_exc()

def write(path, d):
    with open(path + '.part', 'w', encoding='utf-8') as f: json.dump(d, f, separators=(',', ':'))
    os.replace(path + '.part', path)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('--game', required=True); a.add_argument('--mod-dos'); a.add_argument('--out', required=True)
    a.add_argument('--jobs', type=int, default=max(1, min(4, (os.cpu_count() or 2) - 1))); a.add_argument('--check', action='store_true')
    a.add_argument('--progress-pipe', action='store_true'); a.add_argument('--no-pause', action='store_true')       # (the builder's)
    a = a.parse_args(); say = lambda s: print(s, flush=True); t = time.time()
    stop = lambda why: (say(f'The HD-2D areas stopped: {why}'), sys.exit(1))
    try:
        names = {n.upper() for n in os.listdir(a.game)}; tag = 'ds2' if 'OBJEX.GFF' in names else 'ds1'
        notes = os.path.join(a.out, tag + '.json'); now = {'cutter': cutter(), 'mod': bool(a.mod_dos), 'dates': dates([a.game] + [a.mod_dos]*bool(a.mod_dos))}
    except OSError as e: stop(f'cannot read {e.filename}: {e.strerror}')
    try:
        with open(notes, encoding='utf-8') as f: was = json.load(f)
        known = was['areas'] if was['cutter'] == now['cutter'] and was['mod'] == now['mod'] else {}; known.items()
    except (OSError, ValueError, KeyError, TypeError, AttributeError): was, known = {}, {}
    file = lambda n: os.path.join(a.out, f'{tag}_{n}.hda')
    known = {int(n): v for n, v in known.items() if whole(file(n))}
    if known and was.get('dates') == now['dates'] and len(known) == was.get('count'): return
    import game_files
    try: game = game_files.Game(a.game, a.mod_dos)
    except (OSError, ValueError, KeyError) as e: stop(f'cannot read the game in {a.game}: {e}')
    numbers = game.area_numbers(); good = {}
    for n in numbers:
        game.afresh()
        if n in known and same(game, known[n]): good[n] = known[n]
    todo = [n for n in numbers if n not in good]; now['count'] = len(numbers); now['areas'] = good
    if a.check: sys.exit(3 if todo else 0)
    try:
        os.makedirs(a.out, exist_ok=True)
        for n in os.listdir(a.out):                     # (an area the mod no longer has)
            if n.startswith(tag + '_') and (n.endswith('.part') or n.endswith('.hda') and n[4:-4] not in map(str, numbers)): os.remove(os.path.join(a.out, n))
        if todo:
            from concurrent.futures import ProcessPoolExecutor, as_completed     # (one that is stopped from outside ends this, it doesn't hang)
            say(f'0% | step 1 of {len(todo)} | The 3D maps for the HD-2D view')
            with ProcessPoolExecutor(min(a.jobs, len(todo))) as p:
                done = 0; wrong = None
                for f in as_completed([p.submit(one, (a.game, a.mod_dos, n, file(n))) for n in todo]):
                    n, files, why = f.result()
                    done += 1
                    if why: say(f'area {n} was not cut: {why}'); wrong = why; continue
                    good[n] = files; say(f'{done*100//len(todo)}% | step {min(done + 1, len(todo))} of {len(todo)} | The 3D maps for the HD-2D view')
            if wrong and not good: stop(wrong)
        write(notes, now)                               # (an area that failed isn't in it, and is tried again the next time)
    except RuntimeError as e: stop(str(e))              # (BrokenProcessPool)
    except OSError as e: stop(f'cannot write in {a.out}: {e.strerror or e}')
    if todo: say(f'{len(good)} of {len(numbers)} 3D maps are ready, {len(todo)} of them made now, in {time.time() - t:.0f} s')
    sys.exit(0 if len(good) == len(numbers) else 2)


if __name__ == '__main__': main()

#!/usr/bin/env python3
"""carry_mod.py: what is the player's in an older Obsidian Edition's folder, copied to the one that starts in its place.

    python carry_mod.py --from <the old folder> --to <the other folder>

The mod's Loader keeps in its own folder what the player made with it: the files the mod's README lists under
"Updating". dsun runs this before the Obsidian Edition that came with it first starts in place of an older one
unzipped beside it, or it would start as if the player had never played (runtime/main.c, settle_older_mod).
A file the other folder has already is kept, and nothing in the old folder is changed. It exits with 1, saying
why, when a file can't be copied, and none is then; the copy can be run again. It exits with 3 and copies nothing
when a map's test from the area editor was cut short in the older one: the player's own saves wait in its folder, and
its Loader puts them back at its next start (the mod's dsloader/areatest.py). Copied, that list could be used twice.
"""
import argparse
import hashlib
import json
import os
import secrets
import shutil
import sys

from start_mod import inside

FOLDERS = ('Named saves', 'Named saves (Wake of the Ravager)', 'Journal', 'area-test-saves')
PENDING, WAITS = 'area-test-saves/saves.json', 3    # (the saves to put back; the exit code for them)
LIST, ASIDE = 'carrying-over.json', 'carrying-over-'
OWN_MAPS = ('areas/sl', 'areas/wotr')         # (the player's among the mod's own, which the other folder has)


def names(folder):
    try:
        return sorted(os.listdir(folder))
    except (FileNotFoundError, NotADirectoryError):
        return []


def theirs(old):
    """The player's files in the mod's folder OLD, as paths from it with forward slashes."""
    out = [name for name in names(old) if name == 'settings.json' or name.startswith('settings.json.bad')] + ['dos/RAVITEMS.GFF']
    def unreadable(error):                    # (os.walk passes over a folder it can't read)
        if not isinstance(error, FileNotFoundError):
            raise error
    for top in FOLDERS:
        for folder, dirs, files in os.walk(os.path.join(old, top), onerror=unreadable):
            dirs.sort()
            out += [os.path.relpath(os.path.join(folder, name), old).replace(os.sep, '/') for name in sorted(files)]
    out += [f'{top}/{name}' for top in OWN_MAPS for name in names(os.path.join(old, *top.split('/'))) if name.lower().endswith('.json')]
    return [rel for rel in out if os.path.isfile(os.path.join(old, *rel.split('/'))) and not rel.endswith(('.tmp', '.lock'))]


def digest(path):
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def undo(new):
    """A copy that stopped part-way (LIST says which) taken back: its own folder, and each file it put in NEW that is
    still as it put it and still in the older folder. The older one may have been played since, so what it has now
    is copied, and a file somebody has changed in NEW stays (#395)."""
    listed = os.path.join(new, LIST)
    try:
        with open(listed, encoding='utf-8') as f:
            last = json.load(f)
        old, aside, put = last['from'], last['aside'], dict(last['files'])
    except (FileNotFoundError, ValueError, KeyError, TypeError):
        return
    if os.path.basename(aside).startswith(ASIDE) and os.path.basename(aside) == aside:
        shutil.rmtree(os.path.join(new, aside), ignore_errors=True)
    for rel, was in put.items():
        if not inside(rel):
            continue
        at = os.path.join(new, *rel.split('/'))
        if os.path.isfile(at) and os.path.isfile(os.path.join(old, *rel.split('/'))) and digest(at) == was:
            os.remove(at)
    os.remove(listed)


def carry(old, new):
    """Those files copied to the mod's folder NEW where it has none; how many. All of them or none: they are copied
    into a folder of this copy's own first (never over a file of another's, #399), LIST is written, and then each is
    moved to its place. LIST stays, for undo, until dsun has noted that the copy is done."""
    undo(new)
    aside = os.path.join(new, ASIDE + secrets.token_hex(8))
    os.mkdir(aside)                           # (not mkdtemp: on Windows its files would keep this user's rights alone)
    try:
        put = {}
        for rel in theirs(old):
            if os.path.lexists(os.path.join(new, *rel.split('/'))):
                continue
            to = os.path.join(aside, *rel.split('/'))
            os.makedirs(os.path.dirname(to), exist_ok=True)
            shutil.copy2(os.path.join(old, *rel.split('/')), to)
            put[rel] = digest(to)
        with open(os.path.join(aside, LIST), 'w', encoding='utf-8') as f:
            json.dump({'from': os.path.abspath(old), 'aside': os.path.basename(aside), 'files': put}, f)
        os.replace(os.path.join(aside, LIST), os.path.join(new, LIST))
        for rel in put:
            to = os.path.join(new, *rel.split('/'))
            os.makedirs(os.path.dirname(to), exist_ok=True)
            shutil.move(os.path.join(aside, *rel.split('/')), to)
    except OSError:
        undo(new)
        raise
    finally:
        shutil.rmtree(aside, ignore_errors=True)
    return len(put)


def main(argv=None):
    ap = argparse.ArgumentParser(description="Copy the player's files from an older Obsidian Edition's folder.")
    ap.add_argument('--from', dest='old', required=True)
    ap.add_argument('--to', dest='new', required=True)
    a = ap.parse_args(argv)
    if os.path.lexists(os.path.join(a.old, *PENDING.split('/'))):
        print(f'not copied: {a.old} has saves of the player\'s to put back first ({PENDING})', file=sys.stderr)
        return WAITS
    try:
        os.makedirs(a.new, exist_ok=True)
        n = carry(a.old, a.new)
    except OSError as e:
        print(f'not copied: {e}', file=sys.stderr)
        return 1
    print(f'{n} files of the player\'s copied from {a.old} to {a.new}', file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())

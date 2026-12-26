"""Folders that hold a whole copy of a game, and ones that don't: one list for the mod's Loader and Dark Sun Recompiled.

Obsidian Edition needs both games, and either program may be the one that looks for the other game (the Loader's
bothgames.whole, Recompiled's holds_copy in runtime/main.c). Both must give the same answer, so both are tested on
these cases. The same file is in both repositories: obsidian-edition/tests/ in darksun-obsidian-edition and tests/unit/
in darksun-recompiled. Change the two together."""
import os
import struct

PROGRAM, RESOURCES = "DSUN.EXE", "RESOURCE.GFF"
OBJECTS = {False: "SEGOBJEX.GFF", True: "OBJEX.GFF"}  # (Shattered Lands', Wake of the Ravager's)
GOG_SIZE = {False: 611408, True: 634416}  # (GOG's DSUN.EXE of each)
TWO_CASES = not os.path.exists(os.path.abspath(__file__).swapcase())  # (two names here may differ by their case alone)


def archive() -> bytes:
    """A GFF archive with one empty picture: its header, the picture, and its table of contents at the end."""
    table = struct.pack("<IIH4s4I", 8, 30, 1, b"BMP ", 1, 1, 28, 100)
    return struct.pack("<4s6I", b"GFFI", 0x30000, 28, 128, len(table), 0, 1) + bytes(100) + table


class Locked(bytes):
    """What a file holds that nobody may read."""


def _names(change):
    """The three files, each with its name put through CHANGE."""
    return lambda files: {change(name): data for name, data in files.items()}


def _without(which):
    return lambda files: {name: data for name, data in files.items() if name != which(files)}


def _holding(which, change):
    """The file WHICH gives holds CHANGE(what it held): None for a folder of that name."""
    return lambda files: {name: change(data) if name == which(files) else data for name, data in files.items()}


def _beside(data):
    """Next to each file, DATA (None: a folder) under the same name with one of its letters small, each letter in turn:
    folders list their names in no order, and one of these should come before the file."""
    return lambda files: {**files, **{name[:i] + name[i].lower() + name[i + 1:]: data
                                      for name in files for i in range(len(name)) if name[i] != "."}}


def _program(files):
    return PROGRAM


def _resources(files):
    return RESOURCES


def _objects(files):
    return next(name for name in files if name not in (PROGRAM, RESOURCES))


# (what the folder is, how its files differ from GOG's, whether it counts as the game)
CASES = [
    ("GOG's", dict, True),
    ("Steam's or a disc's, with another version's program", _holding(_program, lambda data: b"MZ, another version"), True),
    ("names in small letters", _names(str.lower), True),
    ("names with a capital and small letters", _names(str.capitalize), True),
    ("names in mixed case, Objex.GFF", _names(lambda name: name.split(".")[0].capitalize() + "." + name.split(".")[1]), True),
    ("names in mixed case, oBJEX.gFF", _names(lambda name: name.title().swapcase()), True),
]
for _what, _which in (("the program", _program), ("the resources", _resources), ("the objects", _objects)):
    CASES += [
        (f"{_what} missing", _without(_which), False),
        (f"{_what} empty", _holding(_which, lambda data: b""), False),
        (f"a folder in place of {_what}", _holding(_which, lambda data: None), False),
    ]
    if _which is not _program:
        CASES += [
            (f"{_what} half copied", _holding(_which, lambda data: data[:len(data) // 2]), False),
            (f"{_what} all zeros", _holding(_which, lambda data: bytes(len(data))), False),
            (f"{_what} at full length, only the start copied",
             _holding(_which, lambda data: data[:64] + bytes(len(data) - 64)), False),
        ]
if TWO_CASES:
    CASES += [
        ("whole, folders beside the files with the same names in another case", _beside(None), True),
        ("whole, empty files beside them with the same names in another case", _beside(b""), True),
    ]
if os.name == "posix":
    CASES.append(("a program nobody may read: nothing is read from it", _holding(_program, Locked), True))
    if os.geteuid():  # (root reads everything)
        CASES += [("resources nobody may read", _holding(_resources, Locked), False),
                  ("objects nobody may read", _holding(_objects, Locked), False)]


def lay(folder, sequel: bool, change) -> str:
    """Make FOLDER with the game's files (SEQUEL: Wake of the Ravager's), as CHANGE, one of the CASES', leaves them."""
    files = {PROGRAM: bytes(GOG_SIZE[sequel]), RESOURCES: archive(), OBJECTS[sequel]: archive()}
    os.makedirs(folder)
    for name, data in change(files).items():
        path = os.path.join(folder, name)
        if data is None:
            os.mkdir(path)
            continue
        with open(path, "wb") as f:
            f.write(data)
        if isinstance(data, Locked):
            os.chmod(path, 0)
    return str(folder)

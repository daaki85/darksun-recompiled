#!/usr/bin/env python3
"""The Python unit tests (tests/unit), for the checks, which share them between two machines:

    python3 tests/unit_tests.py --but test_carry_mod      every module but this one, one after the other
    python3 tests/unit_tests.py -j 4 test_carry_mod       this one alone, its tests side by side, four at a time

test_carry_mod stops a copy at every line it runs: about 25 minutes for one processor, where all
the others together take a few.
Only a module whose tests share nothing may run side by side. Fails if a test does, or if a module named has none."""
import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import sys
import time
import unittest

UNIT = Path(__file__).resolve().parent / 'unit'


def tests_of(suite):
    for test in suite:
        if isinstance(test, unittest.TestSuite):
            yield from tests_of(test)
        else:
            yield test


def modules():
    return sorted(p.stem for p in UNIT.glob('test_*.py'))


def names_in(module):
    """The names of MODULE's tests, for one."""
    return [t.id() for t in tests_of(unittest.defaultTestLoader.loadTestsFromName(module))]


def one(name):
    """The test NAME run on its own: (its name, seconds, tests run, skipped, what went wrong)."""
    began, result = time.monotonic(), unittest.TestResult()
    unittest.defaultTestLoader.loadTestsFromName(name).run(result)
    wrong = [text for _, text in result.failures + result.errors] + [f'{t}: passed, and it was to fail' for t in result.unexpectedSuccesses]
    return name, time.monotonic() - began, result.testsRun, len(result.skipped), wrong


def side_by_side(wanted, jobs):
    names = [name for module in wanted for name in names_in(module)]
    failed = skipped = ran = 0
    with ProcessPoolExecutor(jobs) as pool:
        for name, seconds, runs, skips, wrong in pool.map(one, names):
            ran, skipped, failed = ran + runs, skipped + skips, failed + bool(wrong)
            print(f'{name} ... {"FAIL" if wrong else "skipped" if skips else "ok"} ({seconds:.0f} s)', flush=True)
            print(*wrong, sep='\n', end='\n' if wrong else '', flush=True)
    print(f'Ran {ran} tests, {skipped} skipped, {failed} failed')
    return not failed and ran >= len(names)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('module', nargs='*', help='the modules to run (every one if none is named)')
    parser.add_argument('--but', action='append', default=[], metavar='MODULE', help='leave this one out')
    parser.add_argument('-j', type=int, default=0, metavar='N', help='each test in a process of its own, N at a time')
    args = parser.parse_args(argv)
    unknown = sorted({*args.module, *args.but} - set(modules()))
    if unknown:
        parser.error(f'no such module in tests/unit: {", ".join(unknown)}')
    sys.path.insert(0, str(UNIT))
    wanted = [m for m in args.module or modules() if m not in args.but]
    empty = [m for m in wanted if m in args.module and not names_in(m)]
    if not wanted or empty:
        parser.error(f'no tests in {", ".join(empty) or "what is left"}')
    if args.j:
        return 0 if side_by_side(wanted, args.j) else 1
    suite = unittest.defaultTestLoader.loadTestsFromNames(wanted)
    return 0 if unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful() else 1


if __name__ == '__main__':
    sys.exit(main())

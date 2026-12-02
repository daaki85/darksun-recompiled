"""The soak must verify guest events even when wall-clock input is missed."""
import csv
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from heap_soak import check_curve


class CurveTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.trace = Path(temp.name) / 'trace.csv'
        self.curve = Path(temp.name) / 'curve.csv'

    def trace_cycles(self, sizes):
        with self.trace.open('w', newline='') as f:
            w = csv.writer(f)
            w.writerow('us op size result map region combat valid heap_free heap_largest dos_free dos_largest'.split())
            for i, size in enumerate(sizes):
                for j, op in enumerate(('before_close', 'close', 'open')):
                    w.writerow([i * 3000000 + j * 1000000, op, 0, 0, int(j != 1), 41, 0, 1, 0, 0, size, size])

    def test_first_reopen_gives_memory_back(self):
        self.trace_cycles([60000, 61024, 61024])
        check_curve(self.trace, 0, 3, 8, self.curve, region=41, combat=False)

    def test_drift_and_missing_round_trip(self):
        self.trace_cycles([60000, 60000, 59984])
        with self.assertRaisesRegex(ValueError, 'stabilize'):
            check_curve(self.trace, 0, 3, 8, self.curve)
        with self.assertRaisesRegex(ValueError, '3/4'):
            check_curve(self.trace, 0, 4, 8, self.curve)

    def test_reopen_in_wrong_area_or_before_final_escape(self):
        self.trace_cycles([60000])
        with self.assertRaisesRegex(ValueError, 'expected region'):
            check_curve(self.trace, 0, 1, 2, self.curve, region=40)
        with self.assertRaisesRegex(ValueError, 'combat'):
            check_curve(self.trace, 0, 1, 2, self.curve, combat=True)
        with self.assertRaisesRegex(ValueError, 'last map state'):
            check_curve(self.trace, 0, 1, 3, self.curve)


if __name__ == '__main__':
    unittest.main()

"""A release is published only after every job that tests has passed (.github/workflows/build.yml)."""
import re
import unittest
from pathlib import Path

WORKFLOW = Path(__file__).resolve().parents[2] / '.github/workflows/build.yml'
# Jobs a release does not wait for: the ones that make room for it, publish it and tidy up after it,
# and the measurement that never runs on a release
NOT_TESTS = {'make-room', 'publish', 'give-back', 'ravager-wide'}


def jobs():
    """Each job's name with the jobs it needs."""
    text = WORKFLOW.read_text(encoding='utf-8').split('\njobs:\n', 1)[1]
    parts = re.split(r'^  ([\w-]+):\n', text, flags=re.M)
    found = {}
    for name, body in zip(parts[1::2], parts[2::2]):
        needs = re.search(r'^    needs: \[?([\w, -]+)', body, flags=re.M)
        found[name] = set(re.findall(r'[\w-]+', needs[1])) if needs else set()
    return found


class ReleaseGate(unittest.TestCase):
    def test_publish_waits_for_every_job_that_tests(self):
        needs = jobs()
        waits, queue = set(), ['publish']
        while queue:
            for job in needs[queue.pop()] - waits:
                waits.add(job)
                queue.append(job)
        self.assertIn('linux', needs)
        self.assertEqual(set(needs) - NOT_TESTS - waits, set())


if __name__ == '__main__':
    unittest.main()

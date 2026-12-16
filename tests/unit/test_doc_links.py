"""tools/check_doc_links.py: the documents' links resolve in the checkout and in a release's flattened
layout (tools/stage_release_docs.sh), and the check itself sees a broken file, a broken heading and a
link that only works in the checkout."""
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / 'tools'))
import check_doc_links  # noqa: E402


class DocLinks(unittest.TestCase):
    def test_every_link_resolves(self):
        problems = check_doc_links.staged_problems() + check_doc_links.checkout_problems()
        self.assertEqual(problems, [])

    def test_broken_links_are_named(self):
        with tempfile.TemporaryDirectory() as d:
            top = Path(d)
            (top / 'PLAYING.md').write_text('# Quick start\n\n## The mod\n')
            (top / 'README.md').write_text(
                '[a](PLAYING.md#quick-start) [b](PLAYING.md#the-mod) [c](PLAYING.md#gone) [d](docs/PLAYING.md)\n'
                '`[e](nowhere.md)` [f](https://github.com/daaki85/darksun-recompiled/blob/main/docs/PLAYING.md#sound)\n'
                '[g](https://github.com/daaki85/darksun-recompiled/blob/main/docs/NOWHERE.md) [h](https://example.com/x)\n')
            problems = check_doc_links.check(top / 'README.md', top, REPO)
        self.assertEqual(problems, ['README.md: PLAYING.md#gone: no heading #gone in PLAYING.md',
                                    'README.md: docs/PLAYING.md: no such file',
                                    'README.md: https://github.com/daaki85/darksun-recompiled/blob/main/docs/NOWHERE.md: no such file'])


if __name__ == '__main__':
    unittest.main()

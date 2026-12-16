#!/usr/bin/env python3
"""check_doc_links.py: the documents' links resolve, in the checkout and in a release.

    python3 tools/check_doc_links.py            # both checks; exit 1 naming each broken link

A release flattens the player's documents (tools/stage_release_docs.sh: README.md, PLAYING.md and
LICENSE.txt at its top folder), so a link that works in the checkout can break in the download
(the documentation review of 15 December 2026 found 21). This stages those documents into a
temporary folder, as both downloads have them, and checks every link in them, then checks the
checkout's README.md, CHANGELOG.md and docs/**/*.md.

A link is checked when it is local (a path, with or without a #fragment) or a full address of this
repository's main branch (https://github.com/daaki85/darksun-recompiled/blob/main/<path>, or
raw.githubusercontent.com's): the file must be there (in the checkout, for a full address), and a
fragment in a Markdown file must name one of its headings, as GitHub makes their anchors. Other
addresses are left alone: nothing is fetched. Links inside code blocks and code spans are skipped.
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
FULL = re.compile(r"^https://(?:github\.com/daaki85/darksun-recompiled/(?:blob|tree)/main|"
                  r"raw\.githubusercontent\.com/daaki85/darksun-recompiled/main)/([^?#]*)(?:\?[^#]*)?(?:#(.*))?$")
LINK = re.compile(r"!?\[(?:[^\[\]]|\[[^\]]*\])*\]\(\s*<?([^)\s>]+)>?(?:\s+\"[^\"]*\")?\s*\)")
HTML = re.compile(r"""<(?:a|img)\s[^>]*?(?:href|src)=["']([^"']+)["']""", re.I)
ANCHOR = re.compile(r"""<a\s[^>]*?(?:id|name)=["']([^"']+)["']""", re.I)


def strip_code(text):
    text = re.sub(r"^(```|~~~).*?^\1[^\n]*$", "", text, flags=re.S | re.M)
    return re.sub(r"`[^`\n]*`", "", text)


def slug(heading):
    h = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", heading)   # (a link: its text)
    h = re.sub(r"<[^>]+>", "", h).strip().lower()
    h = re.sub(r"[^\w\- ]", "", h)
    return h.replace(" ", "-")


def anchors(path, cache={}):
    if path not in cache:
        text = path.read_text(encoding="utf-8")
        found, seen = set(), {}
        for line in re.sub(r"^(```|~~~).*?^\1[^\n]*$", "", text, flags=re.S | re.M).splitlines():
            m = re.match(r"^#{1,6}\s+(.*?)\s*#*\s*$", line)
            if m:
                s = slug(m.group(1))
                n = seen.get(s, 0)
                found.add(s if n == 0 else f"{s}-{n}")
                seen[s] = n + 1
        found.update(a.lower() for a in ANCHOR.findall(text))
        cache[path] = found
    return cache[path]


def check(doc, base_dir, repo_root):
    """The broken links of DOC: local ones against BASE_DIR, full addresses against REPO_ROOT."""
    bad = []
    text = strip_code(doc.read_text(encoding="utf-8"))
    for target in LINK.findall(text) + HTML.findall(text):
        full = FULL.match(target)
        if full:
            path, frag = repo_root / full.group(1), full.group(2)
        elif re.match(r"^[a-z][a-z0-9+.-]*:", target, re.I) or target.startswith("//"):
            continue                                  # (another site, or mailto:: not fetched)
        else:
            rel, _, frag = target.partition("#")
            path = (doc.parent / rel) if rel else doc
        if not path.exists():
            bad.append(f"{doc.relative_to(base_dir)}: {target}: no such file")
        elif frag and path.suffix == ".md" and frag.lower() not in anchors(path):
            bad.append(f"{doc.relative_to(base_dir)}: {target}: no heading #{frag} in {path.name}")
    return bad


def staged_problems():
    with tempfile.TemporaryDirectory(prefix="release-docs-") as out:
        subprocess.run(["sh", str(REPO / "tools" / "stage_release_docs.sh"), out], cwd=REPO, check=True)
        top = Path(out)
        return [f"release: {p}" for doc in sorted(top.glob("*.md")) for p in check(doc, top, REPO)]


def checkout_problems():
    docs = [REPO / "README.md", REPO / "CHANGELOG.md"] + sorted((REPO / "docs").rglob("*.md"))
    return [p for doc in docs for p in check(doc, REPO, REPO)]


def main():
    problems = staged_problems() + checkout_problems()
    for p in problems:
        print(p)
    print(f"check_doc_links.py: {len(problems)} broken link(s)" if problems else "check_doc_links.py: every link resolves")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

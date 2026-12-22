"""Deletes the repository's stale branches (.github/workflows/branch-cleanup.yml runs it).

Cloud sessions (Claude's, Codex's) can make branches but not delete them, and GitHub's "Automatically
delete head branches" only removes a branch whose pull request is *merged*. This sweeps up the rest.

A branch is STALE, and deleted, when any of these holds:
  1. a merged pull request had it as its head, and the branch's tip is still that PR's head commit
     (nothing was pushed to it after the merge);
  2. a pull request that had it as its head was closed without merging more than CLOSED_GRACE_DAYS
     ago, and the tip is still that PR's head commit;
  3. its tip is already in a base branch (BASES, plus the default branch), and the tip commit is
     older than CONTAINED_GRACE_DAYS (a branch made a moment ago from the base looks the same);
  4. DELETE_ONCE names it with its full tip commit: a list the user approved. A branch whose tip
     has moved since is kept.

A branch is NEVER deleted when:
  - it is the default branch, a base in BASES, a name in KEEP_BRANCHES, or matches KEEP_PATTERNS
    (release branches);
  - an open pull request has it as its head or its base;
  - none of the rules above holds (a branch with no pull request and commits of its own: listed in
    the run's summary for a person to decide).

A deleted branch's commits stay reachable: a pull request keeps refs/pull/N/head and its page has a
"Restore branch" button.

Environment: GH_TOKEN (contents: write), REPO (owner/name), DRY_RUN ("true" lists, deletes nothing),
BASES, KEEP_BRANCHES (comma-separated), DELETE_ONCE (NAME=SHA, separated by spaces, optional),
GITHUB_STEP_SUMMARY (optional).
"""

import datetime
import fnmatch
import json
import os
import subprocess
import sys
import urllib.parse

CLOSED_GRACE_DAYS = 2
CONTAINED_GRACE_DAYS = 3
KEEP_PATTERNS = ["main", "master", "obsidian-edition", "release", "release/*", "release-*",
                 "releases/*", "gh-pages"]


def api(path, method="GET"):
    out = subprocess.run(["gh", "api", "-X", method, path], capture_output=True, text=True)
    if out.returncode != 0:
        raise RuntimeError(f"gh api {method} {path}: {out.stderr.strip()}")
    return json.loads(out.stdout) if out.stdout.strip() else None


def pages(path):
    sep = "&" if "?" in path else "?"
    page = 1
    while True:
        batch = api(f"{path}{sep}per_page=100&page={page}")
        if not batch:
            return
        yield from batch
        if len(batch) < 100:
            return
        page += 1


def when(stamp):
    return datetime.datetime.fromisoformat(stamp.replace("Z", "+00:00"))


def split(name):
    return [part.strip() for part in os.environ.get(name, "").split(",") if part.strip()]


def main():
    repo = os.environ["REPO"]
    dry = os.environ.get("DRY_RUN", "true").lower() != "false"
    now = datetime.datetime.now(datetime.timezone.utc)
    default = api(f"repos/{repo}")["default_branch"]
    bases = [default] + [b for b in split("BASES") if b != default]
    keep_names = set(split("KEEP_BRANCHES")) | set(bases)
    once = dict(item.rsplit("=", 1) for item in os.environ.get("DELETE_ONCE", "").split())

    branches = {b["name"]: b["commit"]["sha"] for b in pages(f"repos/{repo}/branches")}
    bases = [b for b in bases if b in branches]
    prs = list(pages(f"repos/{repo}/pulls?state=all"))
    own = [p for p in prs if (p["head"].get("repo") or {}).get("full_name") == repo]
    open_heads = {p["head"]["ref"] for p in own if p["state"] == "open"}
    open_bases = {p["base"]["ref"] for p in prs if p["state"] == "open"}

    deleted, kept, waiting, undecided = [], [], [], []
    for name, tip in sorted(branches.items()):
        if name in keep_names or any(fnmatch.fnmatch(name, pat) for pat in KEEP_PATTERNS):
            kept.append((name, "a base, release or kept branch"))
            continue
        if name in open_heads or name in open_bases:
            kept.append((name, "an open pull request"))
            continue
        if name in once and once[name] != tip:
            kept.append((name, "on the one-time list, but changed since it was approved"))
            continue
        reason = "on the one-time list" if name in once else None
        for p in own if reason is None else ():
            if p["head"]["ref"] != name or p["head"]["sha"] != tip:
                continue
            if p["merged_at"]:
                reason = f"#{p['number']} merged"
                break
            if p["closed_at"]:
                if (now - when(p["closed_at"])).days >= CLOSED_GRACE_DAYS:
                    reason = f"#{p['number']} closed without merging"
                    break
                waiting.append((name, f"#{p['number']} closed under {CLOSED_GRACE_DAYS} days ago"))
                reason = "waiting"
                break
        if reason is None:
            for base in bases:
                cmp = api(f"repos/{repo}/compare/{urllib.parse.quote(base, safe='')}..."
                          f"{urllib.parse.quote(tip)}")
                if cmp["ahead_by"] == 0:
                    age = now - when(api(f"repos/{repo}/commits/{tip}")["commit"]["committer"]["date"])
                    if age.days >= CONTAINED_GRACE_DAYS:
                        reason = f"already in {base}"
                    else:
                        waiting.append((name, f"already in {base}, tip under {CONTAINED_GRACE_DAYS} days old"))
                        reason = "waiting"
                    break
        if reason is None:
            undecided.append(name)
            continue
        if reason == "waiting":
            continue
        if not dry:
            try:
                api(f"repos/{repo}/git/refs/heads/{urllib.parse.quote(name, safe='/')}", "DELETE")
            except RuntimeError as err:
                kept.append((name, f"delete failed: {err}"))
                continue
        deleted.append((name, reason))

    verb = "Would delete" if dry else "Deleted"
    lines = [f"## Branch cleanup of {repo}{' (dry run)' if dry else ''}", "",
             f"### {verb} ({len(deleted)})"]
    lines += [f"- `{n}`: {r}" for n, r in deleted] or ["- none"]
    lines += ["", f"### Kept ({len(kept)})"] + ([f"- `{n}`: {r}" for n, r in kept] or ["- none"])
    lines += ["", f"### Stale after a grace period, deleted by a later run ({len(waiting)})"]
    lines += [f"- `{n}`: {r}" for n, r in waiting] or ["- none"]
    lines += ["", f"### No pull request and commits of their own: for a person to decide ({len(undecided)})"]
    lines += [f"- `{n}`" for n in undecided] or ["- none"]
    text = "\n".join(lines) + "\n"
    print(text)
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as fh:
            fh.write(text)
    return 1 if any(r.startswith("delete failed") for _, r in kept) else 0


if __name__ == "__main__":
    sys.exit(main())

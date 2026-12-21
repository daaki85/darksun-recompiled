# Notes for Claude

**Git.** The repository is `daaki85/darksun-recompiled`. Work on a `claude/<task>` branch (Branch
names, below) made from `origin/main`; other sessions push to `main` too, so fetch and rebase onto
`origin/main` before every push. The work goes in by a pull request into `main`.

**Branch names.** A cloud session is handed a random branch name (`claude/eloquent-bohr-g8rr37`,
`ccr-7f9f358f-nn0os3`). Don't use it: this rule is the user's standing permission to push to a
branch named after the task instead. Before the first commit or push, make `claude/<task>` (never
push the random name: a session can make branches but not delete them, so it would be left behind
for the user to delete by hand), where `<task>` is two to five lowercase words joined by hyphens
saying what the work is (`claude/vga-planar-writes`, `claude/sound-driver-relift`); check
`git ls-remote origin` that it is free, else add `-2`. Commit and push there, and say the name in
the first reply. If the user names a branch, or the work continues an existing branch, use that
one.

**Stale branches.** The Branch cleanup workflow (`.github/workflows/branch-cleanup.yml`, daily and after
every push to `main`) deletes a branch once its pull request is merged, two days after one is closed
unmerged, or three days after its tip is already in `main`; never one with an open pull request. A
branch with no pull request and commits of its own stays, so open a pull request for work worth
keeping, and start a new branch rather than pushing to one whose pull request has merged.

**Review images.** Follow [Pull request images](AGENTS.md#pull-request-images). The shared
`pr-assets` branch is exempt from the task branch naming and pull request rules. Screenshots of
the games are fine there and in pull requests (the user's rule, 2026-12-20); the game files
themselves stay out, as below.

**Game text.** Any line this program adds or changes that a player reads in the games' boxes
(messages, labels, button words) follows the mod's
[writing style guide](https://github.com/daaki85/darksun-obsidian-edition/blob/obsidian-edition/obsidian-edition/grey-isles/WRITING-STYLE.md)
and its checklist (the user's rule, 2026-12-20). Read the guide in full before writing, not from
memory, run every line through all of its checklist items, and say in the pull request which checks
ran (the user's ask, 2026-12-21).

**Game files.** This repository holds no game data or code (README.md): never commit the game's
files, their data or anything extracted from them, or a link to a copy of them (screenshots of
the games running are fine). They come from the user's private
repository `daaki85/darksun-installation-files`.

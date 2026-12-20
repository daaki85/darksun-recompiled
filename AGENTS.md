# Dark Sun Recompiled

Target `main` for task pull requests.

## Pull request images

Use the connected GitHub account `daaki85` for repository operations and uploads.
Try the integration first. Request browser sign-in only if the integration cannot
complete the operation and sign-in would resolve the blocker.

Screenshots and comparison pictures of the games running are fine as review images. Never commit or link the games' installation files, their data, or the third-party walkthrough: those stay in the private repository `daaki85/darksun-installation-files` (the game-file rule in [CLAUDE.md](CLAUDE.md), on every branch).

1. For review screenshots and comparisons, reuse this repository's shared
   `pr-assets` branch. If missing, create it from `main` on the first upload.
   Keep review images off task and production branches. Never merge `pr-assets`
   or open a pull request for it.
2. Commit PNGs under `pr-<number>/` using descriptive filenames. With the
   GitHub integration, upload binary data as base64 blobs. Build on the latest
   asset branch tip, preserve existing files and retry concurrent updates
   from the new tip without force-pushing.
3. Fetch each file at the resulting commit and compare its bytes with the
   original. Embed verified images in the PR description with descriptive
   alt text. Preserve unrelated text and update existing comparisons in place.
   Replace the example SHA, number and filename below with the actual values.

   `![Before the fix](https://raw.githubusercontent.com/daaki85/darksun-recompiled/COMMIT_SHA/pr-123/before.png)`

4. Read back the PR and verify the links. Report any upload or
   rendering problems.

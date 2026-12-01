# zmk-dual-mode

A ZMK module that switches a keyboard, split or not, between dongle mode (a dongle runs the keymap over USB) and standalone mode (the keyboard talks to the computer over Bluetooth or USB) with one key, without reflashing.

The spec and plan are `docs/SPEC.md` and `docs/PLAN.md`; follow PLAN's "Rules for agents". zmk-config (`~/github/zmk-config`) is the owner's keyboard config and the test bed: firmware builds there (`DUAL_MODE_DIR=<this checkout> just build all` inside `nix develop`), and its `docs/dual-mode/` keeps the Corne-specific notes and the history up to PLAN 6.7. Never flash hardware.

`README.md` is the user guide; update it with any change to options, shields, the keymap node, packing or flashing. The configs in `tests/examples/` are what CI builds (`tests/build_example.sh`); keep them working copies of what the README describes.

## Git workflow

- Never commit or push to `main`. Every change goes through a pull request.
- One PR per PLAN item (or per standalone fix). Work on a branch such as `dual-mode/6.2-move`.
- Every commit must build.
- Never run force pushes or history rewrites (`reset --hard`, `rebase`, `commit --amend`, `filter-*`), or commands that throw away uncommitted work (`clean -f`, `checkout -f`/`--`, `restore`). Print the exact command for the owner to run and say why it's needed.

## Commit and PR style

Write for someone who hasn't read SPEC.md or PLAN.md.

- PRs are squash-merged. The PR title and description become the commit message, and GitHub adds "(#N)" to the title, so the owner can merge on GitHub without editing anything.
- PR title: a short, plain summary of what changed, e.g. "Let either half be the one that switches". Leave out section numbers and spec codes.
- PR description: a few short bullets, one per change, saying what changed and why in plain words. A PLAN item number or a firmware size can go in a bullet when it helps. No headings, no diff blocks: GitHub already shows the changes.
- Don't put a `Co-Authored-By` or "Generated with Claude Code" line in the PR description. GitHub copies the co-author line from the commits, so it would appear twice.
- Commits on the branch follow the same style: a short summary line, an optional bullet body, and a final `Co-Authored-By: Claude …` line.
- When Claude merges, it may write a better squash message with `gh pr merge --squash --subject … --body …`, for example after many commits. Use the same format and end the body with the `Co-Authored-By` line, because GitHub doesn't add it to a message passed this way.

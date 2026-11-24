| Author | Last editor | Last modified |
|---|---|---|
| Guilherme Villela | Guilherme Villela | 2026-10-27 |

# Open a feature PR

**Runs**: one feature from branch to `develop`, following "Branching & PR
workflow" in `CLAUDE.md`.

## Purpose

One feature, one branch, one PR, with runbook and (if needed) ADR, reviewed by
the other owner and squash-merged.

## Prerequisites

- `gh` authenticated; plain `git fetch` needs
  `-c credential.helper='!gh auth git-credential'` on machines without stored
  HTTPS credentials.
- The feature is **one** unit of behaviour a bench user can name.

## Steps

1. Start from the issue: create it if it does not exist, assign yourself and
   move its card to In progress on the project board. Then
   `git fetch origin && git switch -c feat/<topic> origin/develop`.
   **Sequential PR** (the feature needs a PR still under review): leave from
   that PR's branch instead, and remember its number.
2. Implement. Code only inside `USER CODE` sections of generated files;
   peripheral changes go through the `.ioc` (or are declared as drift).
3. Write or update the runbook in `docs/runbooks/` and add it to the index.
4. If a guarded path or symbol changed (`.github/adr-guard.yml`), write or
   update the ADR in `docs/adr/`, or cite the ADR id in the PR body.
5. Update the header table of every `.md` you touched (last editor, date).
6. Commit in Conventional Commits; push; open the PR against `develop` with
   the template filled, the body starting with `Closes #N`, and the reviewer set:
   `gh pr create --base develop --reviewer carmonaroom` (or `Villela-G`).
   Sequential PR: `--base <parent branch>` and the body starts with
   `Depends on #N`. After #N merges, `git rebase --onto origin/develop
   <old #N head>` and push; GitHub retargets the PR to `develop`.
7. Wait for the checks (`docs-header / check`, `adr-guard / check`,
   `runbook-check / check`, `pr-stack-guard / check`) and
   the review (up to 7 days). Answer comments with new commits, never force-push
   over a reviewed commit.
8. The reviewer squash-merges. The branch is deleted and its history tagged
   `archive/feat-<topic>` by the `archive-merged-branch` workflow.

## Expected result

One commit on `develop` titled like the PR; the issue closed and its card in
Done on the board; `git log archive/feat-<topic>` shows the detailed history.

## Known failures

| Symptom | Cause | Fix |
|---|---|---|
| Issue card stays in Backlog after the PR opened | PR body has no `Closes #N` | Edit the body; the link triggers the board automation |
| `runbook-check` red | `feat` title, no file under `docs/runbooks/` | Add the runbook to the same PR |
| `adr-guard` red | Guarded change without ADR | Add/cite the ADR; the check re-runs when the body is edited |
| `docs-header` red | `.md` edited on the branch, date older than that edit | Update Last editor / Last modified |
| Sequential PR shows the parent's diff | Parent merged by squash, child not rebased | `git rebase --onto origin/develop <old parent head>` and push |
| Push rejected for `.github/workflows` | Token without `workflow` scope | `gh auth refresh -h github.com -s workflow` |
